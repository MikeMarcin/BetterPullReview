#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_LAUNCH_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_LAUNCH_HPP

#include "bpr/application/agent_workspace.hpp"
#include "bpr/application/agent_workspace_lifetime_guard.hpp"
#include "bpr/application/review_ledger_port.hpp"
#include "bpr/core/agent_activity.hpp"
#include "bpr/core/agent_answer_findings.hpp"
#include "bpr/core/agent_context_supplement.hpp"
#include "bpr/core/agent_cost.hpp"
#include "bpr/core/agent_finding.hpp"
#include "bpr/core/agent_grant.hpp"
#include "bpr/core/agent_profile.hpp"
#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/agent_session.hpp"
#include "bpr/core/agent_session_options.hpp"
#include "bpr/core/agent_setup.hpp"
#include "bpr/core/agent_steering.hpp"
#include "bpr/core/agent_turn.hpp"
#include "bpr/core/antigravity_review_scope.hpp"
#include "bpr/core/check_tools.hpp"
#include "bpr/core/launch_profile.hpp"
#include "bpr/core/review_composition.hpp"
#include "bpr/core/review_round_trip.hpp"

#include <algorithm>
#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::application {
	/// \brief One current file receipt supplied to context construction.
	struct agent_file_context_input
	{
		std::string        Path;
		core::file_receipt Receipt;
		bool               ChangedSinceReview = false;

		auto operator<=>(const agent_file_context_input&) const = default;
	};

	/// \brief Exact identity and revision of one explicitly selected draft.
	struct agent_draft_choice
	{
		core::review_draft_id Id;
		std::uint64_t         Revision = 0U;

		auto operator<=>(const agent_draft_choice&) const = default;
	};

	/// \brief The current unpublished draft observed by the application host.
	///
	/// \details Prose remains in the host observation and never enters the Qt
	/// intent. The choice must match both identity and revision at dispatch.
	struct agent_draft_observation
	{
		agent_draft_choice         Choice;
		core::review_comment_draft Draft;

		auto operator<=>(const agent_draft_observation&) const = default;
	};

	/// \brief Bounded observations approved for one agent invocation.
	///
	/// \details `Private` is the BPR-0238 value supplied by the caller. This
	/// type owns no ledger and performs no load. Notes cross only when their IDs
	/// also appear in `IncludedNotes`; drafts are explicit input values.
	struct agent_context_observation
	{
		core::application_session_id                     ApplicationSession;
		core::agent_revision_binding                     Binding;
		std::string                                      PullRequestUrl;
		std::optional<core::git_commit_oid>              PreviousUpload;
		std::vector<agent_file_context_input>            Files;
		private_ledger_observation                       Private;
		std::optional<core::supplement_semantic_context> Selection;
		std::optional<agent_draft_observation>           CurrentDraft;
		std::vector<local_comment_id>                    IncludedNotes;
		std::optional<agent_draft_choice>                IncludedDraft;
		/// What the reviewer typed for this turn, when this is a chat turn.
		///
		/// \details Empty for every other invocation, and empty is what the
		/// supplement then carries. Keyed to a session here would be keyed to
		/// the wrong one: the launch path allocates the session identity, so
		/// `build_agent_context_supplement` is where the message is bound to
		/// the session it is actually being sent under.
		std::string ChatMessage;
		/// Which reviewer gesture this invocation is for.
		///
		/// \details BPR-0533. The launch panel's start and the side chat's
		/// send are both `ask_about_selection`; a comment-workshop press is
		/// `workshop_comment`. It is here rather than inferred from the fields
		/// below because the entry point is what decides whether an operation
		/// may be carried at all, and a rule that read "an operation is a
		/// workshop turn because an operation is present" would admit itself.
		core::agent_entry_point EntryPoint
			= core::agent_entry_point::ask_about_selection;
		/// Which of the six comment-workshop operations was asked for.
		///
		/// \details Absent for every invocation that is not a workshop press,
		/// and absent is what the supplement then carries. Present under an
		/// entry point that does not admit it is refused here rather than
		/// dropped: an operation quietly removed would ask the agent to revise
		/// a comment without saying how, and an operation quietly kept under a
		/// review would be a workshop request nobody made.
		std::optional<core::workshop_operation> WorkshopOperation;
		/// [[BPR-1091]]. The review-feedback guidance a workshop press sends.
		///
		/// \details Filled by the composition from
		/// `workshop_feedback_supplement` for a press only, and absent while
		/// the label helper is off. Present without an admitted workshop
		/// operation it is refused whole, as an operation riding on another
		/// gesture is.
		std::optional<core::supplement_feedback_guidance> FeedbackGuidance;
		/// [[BPR-1752]], RFC-BPR-0092. The review brief, already within
		/// its bounds (`core::bound_review_brief`); absent for a launch that is
		/// not a review request. The host sets its workspace kind once the
		/// workspace is made.
		std::optional<core::supplement_brief> Brief;
		/// [[BPR-1773]]. The conversation an `ask_about_conversation` turn
		/// is about, already within its bounds (`core::bound_conversation`);
		/// absent for every other launch.
		std::optional<core::supplement_conversation> Conversation;
		/// RFC-BPR-0116 ([[BPR-2073]], [[BPR-2074]]). A returning question's
		/// material, up front: both revisions and the change between them,
		/// or a thread's lines then and now. Absent for every other launch.
		std::optional<core::supplement_returning> Returning;
		/// RFC-BPR-0117 ([[BPR-2076]]). Explain this file's material, up
		/// front: the file's change and its text at the head. Absent for
		/// every other launch.
		std::optional<core::supplement_explain> Explain;
		/// RFC-BPR-0118 ([[BPR-2078]]). Suggest the change's material, up
		/// front: the draft's lines, its words and the lines around them.
		/// Absent for every other launch.
		std::optional<core::supplement_suggest_change> SuggestChange;
		/// [[BPR-2248]]. The commits a Commits selection prompt asks about,
		/// with their messages and own changes, up front. Absent for every
		/// other launch.
		std::optional<core::supplement_commits> Commits;
		/// RFC-BPR-0119 ([[BPR-2080]]). The failed checks a check question
		/// asks about, their provider text quoted, up front. Absent for
		/// every other launch.
		std::optional<core::supplement_check_failure> CheckFailure;
		/// [[BPR-1916]], [[BPR-2463]]. Skills the prompt named, as the host
		/// read them (`application::inline_skills`); empty for every launch
		/// that named none. The launch decides how they reach the run.
		std::vector<core::supplement_skill> Skills;
		/// [[BPR-1935]]. A read-only tour run's composed prompt: the whole
		/// request the tour session sends, built by the application and never
		/// by typed text alone. It travels in its own carrier
		/// (`core::agent_tour_prompt`, bounded by
		/// `core::maximum_tour_prompt_bytes`), not in `ChatMessage`, whose
		/// bound is for what a reviewer types. Empty for every other launch.
		std::string TourPrompt;
		/// [[BPR-2002]], RFC-BPR-0102. What a chat question is about, as the
		/// core decided it, and where the reviewer is looking, named as such.
		/// Absent for every launch that is not a chat question.
		std::optional<core::supplement_subject>    Subject;
		std::optional<core::supplement_looking_at> LookingAt;

		auto operator<=>(const agent_context_observation&) const = default;
	};

	enum class agent_context_failure : std::uint8_t {
		invalid_observation,
		selected_note_missing,
		duplicate_selected_note,
		selected_draft_missing,
		selected_draft_stale,
		selected_draft_invalid,
		/// [[BPR-1935]]. A tour prompt longer than its carrier's bound.
		too_large,
		/// [[BPR-1935]]. A read-only tour run with no tour prompt.
		tour_prompt_missing,
		/// [[BPR-1935]]. A tour prompt on a launch that is not a read-only
		/// tour run.
		tour_prompt_outside_tour_run,
	};

	/// \brief [[BPR-1935]]. The stable name an invocation's refusal carries
	/// for a context failure: `agent_context_too_large`,
	/// `tour_prompt_missing`, `tour_prompt_outside_tour_run`, and
	/// `invalid_agent_context` for every other failure.
	[[nodiscard]] auto refusal_name(agent_context_failure aFailure) noexcept -> std::string_view;

	/// \brief What kind of launch a context is built for.
	enum class agent_context_run : std::uint8_t {
		/// Every launch that is not a read-only tour run.
		ordinary,
		/// [[BPR-1935]]. A read-only tour run ([[BPR-1900]]): the only launch
		/// a tour prompt is admitted on, and one that must carry one.
		read_only_tour,
		/// [[BPR-2141]]. A tool-free tour run whose context is up front (a
		/// fresh Draft Tour, field draft or outline): its prompt, the pull
		/// request's diff in it, travels in the tour prompt's carrier too.
		tool_free_tour,
	};

	/// \brief Builds context only from caller-supplied bounded observations.
	///
	/// \details [[BPR-1935]]. `aRun` says whether this is a read-only tour
	/// run. A tour prompt on any other launch is refused as
	/// `tour_prompt_outside_tour_run`, a tour run without one as
	/// `tour_prompt_missing`, and one over its bound as `too_large`.
	[[nodiscard]] auto build_agent_context_supplement(
		const agent_context_observation& aObservation,
		const core::agent_session&       aSession,
		agent_context_run                aRun = agent_context_run::ordinary)
		-> std::expected<core::agent_context_supplement, agent_context_failure>;

	/// \brief One store-validated full body, ordered exactly as the admitted selection.
	struct agent_private_source_body
	{
		core::private_source_reference              Source;
		std::string                                 Body;
		std::optional<core::retained_agent_finding> Finding = { };
	};
	[[nodiscard]] auto serialize_private_finding(const core::retained_agent_finding&) -> std::string;
	/// \brief [[BPR-1918]]. Whether this app ends a writing or read-only
	/// run on a check that a wrapper's or policy's settings can trip: extra
	/// tools or MCP servers in init, a tool_use outside the list, a block
	/// that is not text in a writing answer, and [[BPR-1916]]'s unreferenced
	/// skill. `relaxed` is a custom agent profile's opt-out: each such check
	/// reports what it would have refused (`check_relaxed`, and a
	/// `tool_activity` noted `relaxed_check_note`) and the run goes on. The
	/// restrictive arguments are passed either way, the workspace stays the
	/// private disposable one, and only text blocks ever become output.
	enum class agent_run_checks : std::uint8_t {
		strict,
		relaxed,
	};

	/// \brief Host admission snapshot and explicit settings for one invocation.
	/// The host persists AdmittedRun before dispatch; the builder verifies correlation,
	/// never allocates identities. Legacy callers omit it until durable host integration.
	/// \brief [[BPR-2007]], [[BPR-2008]], RFC-BPR-0104. The allowances one
	/// Agent tab turn launches with: the narrow write and run allowance in
	/// its scratch folder, and building and testing in its disposable
	/// checkout. Never with a writing or read-only run.
	struct agent_launch_grant
	{
		/// The session's scratch folder, absolute; empty: none.
		std::string ScratchFolder;
		/// The folder was full when the turn started: the agent is told its
		/// path and why, may run what is there, and may not write there.
		bool ScratchFull = false;
		/// The disposable checkout the agent may build and test in; empty: none.
		std::string BuildWorkspace;
		/// The folder's limit as set, for the agent's instruction.
		std::uint32_t ScratchLimitMiB = core::default_agent_scratch_limit_mib;
		/// [[BPR-2068]], RFC-BPR-0115. Edits this worktree: a local draft's
		/// own worktree, where a change run may create, change and delete
		/// files; empty: none. Claude is given write and edit rules confined
		/// to it, Codex a profile that writes only there. It is named as an
		/// untrusted project like a pull request's checkout, so its own agent
		/// settings are not loaded.
		std::string Worktree;
		/// [[BPR-2602]], RFC-BPR-0115's history runs. With `Worktree`: the
		/// author's own Git may run there to fetch, merge and commit, never
		/// to push. Claude is given those Git commands and refused `git push`.
		/// A local draft's runs go to an agent that speaks Claude Code's
		/// stream JSON; Codex's profile is not widened by it.
		bool AuthorGit = false;

		auto operator<=>(const agent_launch_grant&) const = default;
	};

	/// \brief [[BPR-2007]]. Whether a path can be named in a grant: absolute,
	/// with no space, control character, parenthesis or comma, which a
	/// Claude permission rule cannot carry, and (review finding 8) no glob
	/// character, which would widen the rule it is named in.
	[[nodiscard]] inline auto valid_agent_grant_path(const std::string_view aPath) noexcept -> bool
	{
		if (aPath.empty() || aPath.size() > 1024U || aPath.front() != '/') {
			return false;
		}
		for (const auto character : aPath) {
			if (static_cast<unsigned char>(character) <= 0x20U || character == 0x7F || character == '(' || character == ')' || character == ',' || character == '"' || character == '\\'
				|| character == '*' || character == '?' || character == '[' || character == ']' || character == '{' || character == '}') {
				return false;
			}
		}
		return true;
	}

	/// \brief [[BPR-2008]]. Whether a disposable checkout can be named in a
	/// grant: absolute, with no control character, quote or backslash. Only
	/// Codex's profile names it, so a space is allowed.
	[[nodiscard]] inline auto valid_agent_build_path(const std::string_view aPath) noexcept -> bool
	{
		if (aPath.empty() || aPath.size() > 4096U || aPath.front() != '/') {
			return false;
		}
		return std::ranges::none_of(aPath, [](const char aCharacter) { return static_cast<unsigned char>(aCharacter) < 0x20U || aCharacter == 0x7F || aCharacter == '"' || aCharacter == '\\'; });
	}

	/// \brief The name of the Codex permissions profile a granted launch defines.
	inline constexpr std::string_view codex_grant_profile = "betterpullreview_grant";

	/// \brief [[BPR-2008]]. The build and test programs Claude may run when
	/// builds are granted, each as a `Bash(NAME:*)` rule. Every one of them
	/// runs the pull request's own code; the question says so.
	inline constexpr std::array<std::string_view, 22> claude_build_programs = {
		"cmake", "ctest", "make", "ninja", "meson", "bazel", "npm", "npx", "pnpm", "yarn", "cargo",
		"go", "gradle", "./gradlew", "mvn", "dotnet", "swift", "xcodebuild", "pytest", "python3 -m pytest", "tox", "just"
	};
	/// \brief [[BPR-2602]]. The Git commands a history run's Claude may run in
	/// the worktree, each as `Bash(git NAME:*)`: reading, fetching, merging
	/// and committing. Never `push`, which is refused by name.
	inline constexpr std::array<std::string_view, 11> claude_author_git_commands = {
		"status", "log", "diff", "show", "remote", "rev-parse", "fetch", "merge", "add", "commit", "ls-remote"
	};
	/// \brief [[BPR-2007]]. The interpreters Claude may run a scratch file
	/// with, each as `Bash(NAME FOLDER/*)`. Review finding 2 (2026-11-11):
	/// nothing runs a file directly and nothing changes a mode, since
	/// `Bash(FOLDER/*)` matched `FOLDER/../../usr/bin/touch WORKSPACE/x` and
	/// `chmod +x FOLDER/*` matched `chmod +x FOLDER/a WORKSPACE/file`.
	inline constexpr std::array<std::string_view, 5> claude_scratch_runners = {
		"python3", "python", "node", "ruby", "perl"
	};
	/// \brief Review finding 2. A Claude run granted a scratch folder is
	/// denied running any runner with a parent step in a path, so a runner
	/// rule cannot reach a file outside the folder (`python3 FOLDER/../x.py`).
	/// A deny rule wins over every allow rule, the reviewer's own included,
	/// for that run. Re-review N5 (2026-11-11): it names the runners, so it
	/// never denies a build program's `cmake ../..` (Claude Code 2.1.319, live).
	[[nodiscard]] inline auto claude_grant_denial(const std::string_view aRunner) -> std::string
	{
		return "Bash(" + std::string{ aRunner } + " */..*)";
	}

	struct agent_launch_options
	{
		core::agent_setting_facts                 Requested;
		core::agent_entry_point                   EntryPoint = core::agent_entry_point::ask_about_selection;
		std::optional<core::agent_run_provenance> AdmittedRun;
		std::vector<agent_private_source_body>    PrivateSources;
		bool                                      WritingOnly = false;
		/// [[BPR-1900]]. A tour drafting run: the workspace, with read-only
		/// tools only (`claude_read_only_restrictions`,
		/// `codex_read_only_arguments`).
		bool ReadOnlyTools = false;
		/// [[BPR-1918]]. Strict unless a custom profile opted out.
		agent_run_checks RunChecks = agent_run_checks::strict;
		/// [[BPR-2007]], [[BPR-2008]]. None launches exactly as before.
		std::optional<agent_launch_grant> Grant;
		/// [[BPR-2307]]. A custom Codex agent's "Rely on the launcher's
		/// sandbox": a granted run turns Codex's own sandbox off
		/// (`core::decide_codex_sandbox`); a read-only run stays read-only.
		/// Refused for any other protocol.
		bool RelyOnLauncherSandbox = false;
		/// RFC-BPR-0104, third review round (F1). The disposable checkout BPR
		/// made from the pull request, as the turn runs in it, as its
		/// canonical path and as the system names the opened folder
		/// (`agent_checkout_spellings`); empty for the reviewer's own checkout. Its own
		/// agent settings are the pull request's, so they are never loaded:
		/// Claude Code reads only the user's settings (`--setting-sources
		/// user`), and Codex is told the checkout is an untrusted project
		/// (`codex_untrusted_project_argument`). A grant that names the
		/// checkout, or any Codex grant, needs it.
		std::vector<std::string> PullRequestCheckout;
		/// [[BPR-2138]], RFC-BPR-0101 (owner, 2026-11-12). The launch path,
		/// whose session mode the launch keeps: a fresh path saves no
		/// session and never resumes one.
		core::agent_run_path Path = core::agent_run_path::agent_tab;
		/// [[BPR-2139]], RFC-BPR-0104. The agent's MCP servers setting; a
		/// fresh path keeps MCP off whatever it says.
		core::agent_mcp_servers McpServers = core::agent_mcp_servers::off;
		/// RFC-BPR-0132 ([[BPR-2437]]). The agent's Web search setting;
		/// read-only, Enhance, and fresh one-off runs keep web search off
		/// whatever it says.
		core::agent_web_search WebSearch = core::agent_web_search::off;
		/// RFC-BPR-0143 ([[BPR-2565]]). The tools a check question may use
		/// (`core::check_tools_for`); empty for every other run. Only with
		/// `WritingOnly` on Claude's stream JSON: the tool-free restrictions
		/// give way to exactly these tools, and the init frame is read back
		/// against them. AC09 ([[BPR-2604]]): or on an Agent tab turn of the
		/// conversation Ask more on a check answer continued, which keeps the
		/// Agent tab's own tools and gains exactly these
		/// (`core::claude_check_tools_turn_restrictions`).
		std::vector<core::check_tool_name> CheckTools;
		/// [[BPR-2140]], RFC-BPR-0107. A built-in prompt's instructions, kept
		/// apart from the run's material: Claude's inline
		/// `--append-system-prompt`, Codex `exec`'s `developer_instructions`,
		/// or pasted at the start of the message (`Instructions` says
		/// message, the App Server, or past `maximum_system_prompt_argument_bytes`).
		std::string                      SystemInstructions;
		core::agent_instruction_delivery Instructions = core::agent_instruction_delivery::system_prompt;
		/// [[BPR-2264]]. The Writing style Feature as `writing_style_for`
		/// gives it; empty: none. It follows every other instruction: at the
		/// end of the system prompt, or, where the instructions are pasted,
		/// as the request's last field, `writing_style`.
		/// [[BPR-2270]]: `prompt_features_for` puts Comment labels before the
		/// Writing style here, when the request carries both. [[BPR-2222]]: an
		/// Agent tab family turn puts `agent_tab_instructions` here, the
		/// Agent tab contract and each declared block Feature's contract
		/// ahead of those two (RFC-BPR-0129 classes 2 and 4).
		std::string WritingStyle;
		/// [[BPR-2463]] (owner, 2026-12-01). The agent's Skills setting.
		/// The launch asks `core::decide_skill_delivery` with it, the
		/// protocol and the run's tools: a run that cannot load a skill
		/// copies it whatever this says.
		core::skill_delivery SkillDelivery = core::skill_delivery::native;
		/// RFC-BPR-0134 ([[BPR-2485]], AC09). Try this fix: the added
		/// agent's launch profile with one remedy's edit, for this run only.
		/// `agent_entry_process` renders with it in place of the entry's
		/// when it is of the entry's own Standard; nothing is saved.
		std::optional<core::launch_profile> TriedLaunch;
	};

	/// \brief [[BPR-2140]]. How a launch delivered its instructions, as the
	/// launch request records it.
	enum class agent_instructions_route : std::uint8_t {
		none,
		system_prompt,
		pasted,
	};

	/// \brief [[BPR-2139]]. What an MCP-off Claude launch carries when no
	/// restriction already does.
	inline constexpr std::array<std::string_view, 3> claude_mcp_off_arguments = { "--strict-mcp-config", "--mcp-config", core::claude_empty_mcp_configuration };

	/// \brief RFC-BPR-0104, third review round (F1). The `-c` value that
	/// makes Codex treat each checkout path as an untrusted project for the
	/// run. Codex merges it into the reviewer's `projects` table: it
	/// overrides the entries for these paths and leaves the others (fourth
	/// review, 2026-11-11), so every spelling Codex may key the checkout by
	/// must be named (`agent_checkout_spellings`). Established 2026-11-11
	/// against Codex 0.167.0: without it, a turn whose working folder is
	/// writable (a build grant, or the reviewer's own `workspace-write` mode
	/// under `exec`) writes `trust_level = "trusted"`
	/// for the checkout into the reviewer's `~/.codex/config.toml` and loads
	/// the checkout's `.codex/config.toml`, whose `mcp_servers` then run
	/// outside the sandbox. Untrusted, the checkout's configuration, hooks
	/// and rules are not loaded and nothing is written. Codex matches the
	/// kernel's path for its working folder, so the host passes that too.
	[[nodiscard]] auto codex_untrusted_project_argument(std::span<const std::string> aCheckout) -> std::string;

	/// \brief Effect-lane source claim, released after the private input write or refusal.
	class agent_input_claim
	{
	public:
		virtual ~agent_input_claim()                                  = default;
		[[nodiscard]] virtual auto permitted() const noexcept -> bool = 0;
		virtual void               release() noexcept                 = 0;
	};
	/// \brief Owner look v006 ([[BPR-1753]]): what a run is for. A
	/// catalog run asks a Codex App Server for its models (`model/list`) and
	/// nothing else: no thread, no turn, no context.
	enum class agent_launch_purpose : std::uint8_t {
		conversation,
		model_catalog,
		/// RFC-BPR-0131 ([[BPR-2426]]). An Antigravity ACP session check:
		/// `initialize`, `session/new`, then `session/close` when the agent
		/// advertises it, and nothing else; never a prompt. The session's
		/// options are the run's `ModelCatalog`.
		session_check,
	};

	class agent_native_connection_port;

	/// \brief RFC-BPR-0134 ([[BPR-2480]]). How a launch's arguments are
	/// written: the profile, what the run needs said, the entry's own
	/// arguments in front, and what the argument checks expect of it.
	///
	/// \details Every change to a built launch (a native turn's resume, an
	/// Antigravity record, an added agent's profile and arguments) changes
	/// these and renders again through `render_agent_launch`, so the checks
	/// read the list that is started.
	struct agent_rendered_launch
	{
		core::launch_profile     Profile;
		core::launch_intent      Intent;
		std::vector<std::string> Fixed;
		/// A Claude launch's expectation (`core::inspect_claude_arguments`).
		std::optional<core::claude_argument_expectation> Claude;
		/// A Codex launch's sandbox (`core::inspect_codex_sandbox_arguments`)
		/// and, with the request's `WebSearch`, its web search overrides.
		std::optional<core::codex_sandbox_mode> CodexSandbox;
		/// RFC-BPR-0134 ([[BPR-2485]], AC09). Try this fix's profile for this
		/// run only (`agent_launch_options::TriedLaunch`).
		std::optional<core::launch_profile> Tried;

		auto operator<=>(const agent_rendered_launch&) const = default;
	};

	/// \brief What one agent process is started with.
	struct agent_launch_request
	{
		core::agent_protocol     Protocol = core::agent_protocol::external_terminal;
		core::agent_session_id   Session;
		std::string              Executable;
		std::vector<std::string> Arguments;
		/// RFC-BPR-0134. How `Arguments` were rendered; none for a launch
		/// written by hand (a status or version probe).
		std::optional<agent_rendered_launch> Rendered;
		/// Explicit accepted workspace; the launcher never inherits host cwd.
		std::string WorkingDirectory;
		/// [[BPR-2440]]. Accepted spellings of `WorkingDirectory` (raw,
		/// canonical, and opened kernel path). Claude and Codex App Server
		/// must report one of these at startup. Codex JSONL may omit its cwd.
		std::vector<std::string> ExpectedWorkingDirectories;
		/// Materialised from the profile's environment-name allowlist.
		std::vector<std::pair<std::string, std::string>> Environment;
		/// Initial protocol input; complete context for non-App-Server modes.
		std::string Input;
		/// App Server context held until its initialized thread is identified.
		std::string DeferredContext;
		/// Present only for a workspace with durable recovery ownership. A
		/// requested guard must be retained or launch refuses before execution.
		std::optional<agent_workspace_lifetime_guard> WorkspaceLifetimeGuard;
		core::agent_run_id                            Run;
		core::agent_runtime_metadata                  Metadata;
		std::optional<core::agent_run_provenance>     AdmittedRun;
		bool                                          WritingOnly = false;
		std::shared_ptr<agent_input_claim>            PrivateInputClaim;
		/// [[BPR-1753]]. The profile launched, so an added agent's own
		/// program and fixed arguments are found for its slot.
		core::agent_profile_id Profile;
		agent_launch_purpose   Purpose = agent_launch_purpose::conversation;
		/// [[BPR-2007]], [[BPR-2008]]. The grant the turn launched with.
		std::optional<agent_launch_grant> Grant;
		/// [[BPR-1900]]. The decoder admits only read-only tool uses.
		bool ReadOnlyTools = false;
		/// [[BPR-2138]]. The launch path; a fresh one is never resumed.
		core::agent_run_path Path = core::agent_run_path::agent_tab;
		/// RFC-BPR-0132 ([[BPR-2437]]). Effective Web search policy for this
		/// launch (always Off for read-only, writing-only, or fresh runs).
		core::agent_web_search WebSearch = core::agent_web_search::off;
		/// RFC-BPR-0143 ([[BPR-2565]]). The check tools this launch was
		/// limited to; the decoder reads the start report against them.
		std::vector<core::check_tool_name> CheckTools;
		/// [[BPR-2140]]. Where the instructions went.
		agent_instructions_route InstructionsRoute = agent_instructions_route::none;
		/// [[BPR-1918]]. How the decoder treats what a wrapper can trip.
		agent_run_checks RunChecks = agent_run_checks::strict;
		/// RFC-BPR-0131 ([[BPR-2427]]). The recorded qualification an
		/// Antigravity launch runs under: its scope, the runtime versions it
		/// admits and the launch arguments it used. An Antigravity launch with
		/// none is never started (`agent_process_launcher::run`).
		std::optional<core::antigravity_qualification> Qualification;
		/// [[BPR-2463]]. How the skills the prompt named reach this run, and
		/// why they are copied when they are; absent when it named none.
		std::optional<core::skill_delivery_decision> Skills;
		/// [[BPR-2463]]. The folder to stage for a run that loads its skills
		/// itself. The agent adapter makes it (a private folder, removed
		/// when the process ends), writes these files and puts its path
		/// wherever `core::skill_stage_placeholder` ends an argument in
		/// `Arguments`. The request's input leads with the stage's command.
		std::optional<core::skill_stage> SkillStage;
		/// [[BPR-2467]]. The staged folder's path, once the agent adapter has
		/// made it; empty before, and for a run that stages nothing. A run
		/// that reports starting there is told so.
		std::string SkillStageFolder;
		/// [[BPR-2004]], RFC-BPR-0103. The sink is told what the agent is
		/// doing and that frames arrive (`agent_stream_kind::activity` and
		/// `heartbeat`), for a running block. Off, it hears answer text
		/// only. The turn's helpers are tracked either way.
		bool ReportActivity = false;
		/// Durable host identity; empty keeps the one-shot protocol contract.
		std::string NativeConversation;
		/// Exact backend handle, never a most-recent lookup or diagnostic field.
		std::string   NativeHandle;
		std::uint64_t NativeTurn      = 2U;
		bool          NativeConnected = false;
		/// Adapter-owned exchange on its process thread; never supplied by Qt.
		agent_native_connection_port* NativeConnection = nullptr;
		/// Durably stores a newly observed handle before the question is written.
		std::shared_ptr<std::function<bool(const std::string&)>> SaveNativeHandle;
		/// [[BPR-2152]] (AC06). How long a run whose answer left a correction
		/// open waits for the successor turn's first frame before the
		/// correction is unknown and the run ends: a dropped correction never
		/// holds the run, or its workspace lease, indefinitely.
		int SteerSuccessorMilliseconds = 30'000;
		/// [[BPR-2261]], RFC-BPR-0103. How long a Claude turn that answered,
		/// with every helper ended, waits for the part that answers a
		/// helper's report back before it ends on the answer it gave. The
		/// part's first frame normally follows the result at once; a report
		/// already answered inside the part before it never starts one.
		int HeldTurnMilliseconds = 30'000;

		auto operator<=>(const agent_launch_request&) const = default;
	};

	using environment_reader
		= std::function<std::optional<std::string>(const std::string&)>;

	[[nodiscard]] auto materialize_agent_environment(
		const core::agent_profile& aProfile,
		const environment_reader&  aParent)
		-> std::vector<std::pair<std::string, std::string>>;

	enum class agent_launch_failure : std::uint8_t {
		invalid_profile,
		profile_session_mismatch,
		unsupported_supplement_schema,
		invalid_runtime_settings,
		unsupported_runtime_settings,
		invalid_run_snapshot,
		input_too_large,
		/// [[BPR-2304]]. A Claude launch's arguments break a rule
		/// `core::inspect_claude_arguments` holds, or ([[BPR-2307]]) a Codex
		/// launch's break one `core::inspect_codex_sandbox_arguments` holds;
		/// nothing is started.
		unsafe_arguments,
	};

	/// \brief [[BPR-1375]]. The settings a tool-free writing launch gives
	/// Claude, as one `--settings` argument.
	///
	/// \details No hook runs, auto-memory neither loads nor writes, and the
	/// three plugins Claude Code 2.1.296 builds in stay off (one of them
	/// otherwise starts a shell in the working directory). Turning that
	/// plugin off is the one use of its name the architecture boundary
	/// admits here.
	/// [[BPR-1891]]. Turning them off is hardening, not a gate. A plugin a
	/// later Claude builds in, or one policy holds on, still loads: the init
	/// frame is still refused for any tool or MCP server it brings, and the
	/// plugins it reports are named in the run's diagnostics rather than
	/// refused.
	/// [[BPR-1896]]. A wrapper may replace these settings outright: Claude
	/// keeps only the last `--settings` it is given, so a wrapper that adds
	/// its own drops all of this one (hooks, auto-memory and the plugins come
	/// back on). The init check enforces only tools and MCP servers; an
	/// auto-memory folder is reported as `memory=on`, not refused.
	/// [[BPR-2259]]. A custom agent is never given these: its own settings,
	/// which can carry its sign-in, would be the ones replaced
	/// (`agent_entry_process`). Claude Code added as itself still is.
	inline constexpr std::string_view claude_writing_settings
		= R"({"disableAllHooks":true,"autoMemoryEnabled":false,"enabledPlugins":{"cc-plugin-agents-md@builtin":false,"cc-plugin-telemetry@builtin":false,"cc-plugin-plugin-authoring@builtin":false}})";

	/// \brief [[BPR-2242]]. The one settings source a Claude launch that
	/// names any reads: the user's own.
	///
	/// \details The person's sign-in to Claude can live there: an
	/// `apiKeyHelper`, or the token and gateway a wrapper's setup writes
	/// (owner, 2026-11-16: Ask in the Agent tab answered through their
	/// wrapper and Draft Tour failed with a 401). Checked against Claude Code
	/// 2.1.319 with a user `apiKeyHelper`: `--setting-sources ""` starts with
	/// `apiKeySource: "none"`, `user` with `"apiKeyHelper"`. So every Claude
	/// launch reads it: the Agent tab in a pull request's checkout, a
	/// tool-free writing run and a read-only drafting run alike. Never
	/// `project` or `local`: those are the working folder's, and a pull
	/// request's checkout holds the pull request's own.
	inline constexpr std::string_view claude_user_setting_source = "user";

	/// \brief [[BPR-1375]]. What every tool-free writing launch appends to
	/// Claude's print-mode arguments.
	///
	/// \details Owner, 2026-10-09: writing runs the installed `claude -p` on
	/// the person's own sign-in. So there is no `--bare`, which reads only
	/// `ANTHROPIC_API_KEY` or an `apiKeyHelper` and never the Claude account
	/// sign-in. What `--bare` also skipped is held off another way: no tools,
	/// every tool denied, an empty strict MCP configuration (which also
	/// keeps the claude.ai connectors out), only the user's own settings
	/// (`claude_user_setting_source`), so no project `CLAUDE.md`, `.claude`
	/// settings or `.mcp.json`, no skills or slash commands, no session
	/// saved, and `claude_writing_settings`. The process also starts in an
	/// empty folder of its own rather than the review workspace.
	/// [[BPR-1896]]. A wrapper can drop or replace any of these, so a writing
	/// run is only as tool-free as the wrapper keeps it. What is enforced is
	/// read back from Claude's init frame: no tool and no MCP server.
	inline constexpr std::array<std::string_view, 13> claude_writing_restrictions = {
		"--tools", "", "--disallowedTools", "*", "--strict-mcp-config", "--mcp-config", R"({"mcpServers":{}})", "--setting-sources", claude_user_setting_source,
		"--disable-slash-commands", "--no-session-persistence", "--settings", claude_writing_settings
	};

	/// \brief [[BPR-1896]]. The variable a tool-free writing launch adds to
	/// Claude's environment; a chat launch never carries it.
	///
	/// \details Claude Code reads it over any settings value, so auto-memory
	/// stays off when a wrapper replaces `claude_writing_settings` but passes
	/// the environment through. Hardening, not a gate: a wrapper that drops
	/// it turns memory back on, and the init frame then reports it.
	inline constexpr std::pair<std::string_view, std::string_view> claude_writing_environment{ "CLAUDE_CODE_DISABLE_AUTO_MEMORY", "1" };

	/// \brief [[BPR-1900]], RFC-BPR-0092 amendment. What a read-only tour
	/// drafting launch appends to Claude's print-mode arguments.
	///
	/// \details The run starts in the review's private workspace. Only Read,
	/// Grep, Glob and Bash are loaded (`--tools`); Read, Grep, Glob and the
	/// read-only shell commands are approved (`--allowedTools`), so in print
	/// mode every other use is denied without a prompt; edits, writes, the
	/// network and subagents are named again in `--disallowedTools`. No MCP
	/// server, only the user's own settings (`claude_user_setting_source`),
	/// no slash commands, no session saved, and `claude_writing_settings`.
	/// The decoder also refuses an init frame that lists another tool or any
	/// MCP server, and any tool use `core::decide_read_only_tool` refuses
	/// (`tool_refused`).
	inline constexpr std::array<std::string_view, 17> claude_read_only_restrictions = {
		"--tools", "Read,Grep,Glob,Bash", "--allowedTools",
		"Read,Grep,Glob,Bash(rg:*),Bash(grep:*),Bash(ls:*),Bash(cat:*),Bash(head:*),Bash(tail:*),Bash(wc:*),Bash(nl:*),Bash(find:*),Bash(git log:*),Bash(git show:*),Bash(git blame:*),Bash(git diff:*),Bash(git grep:*),Bash(git ls-files:*)",
		"--disallowedTools", "Edit,Write,MultiEdit,NotebookEdit,WebFetch,WebSearch,Task", "--permission-mode", "default", "--strict-mcp-config", "--mcp-config", R"({"mcpServers":{}})",
		"--setting-sources", claude_user_setting_source, "--disable-slash-commands", "--no-session-persistence", "--settings", claude_writing_settings
	};

	/// \brief [[BPR-1900]]. What a read-only tour drafting launch gives
	/// `codex exec --json`, before its `-`: Codex's own read-only sandbox (no
	/// writes, no network), no approval prompts, no MCP server and no web
	/// search.
	inline constexpr std::array<std::string_view, 12> codex_read_only_arguments = {
		"--sandbox", "read-only", "-c", "approval_policy=\"never\"", "-c", "mcp_servers={}", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false"
	};

	/// \brief Builds one protocol-specific process request.
	[[nodiscard]] auto build_agent_launch(
		const core::agent_profile&            aProfile,
		const core::agent_context_supplement& aSupplement,
		const environment_reader&             aParent,
		const agent_launch_options&           aOptions = { })
		-> std::expected<agent_launch_request, agent_launch_failure>;

	[[nodiscard]] inline auto build_agent_launch(
		const core::agent_profile&            aProfile,
		const core::agent_context_supplement& aSupplement,
		const environment_reader&             aParent,
		bool                                  aWritingOnly)
		-> std::expected<agent_launch_request, agent_launch_failure>
	{
		return build_agent_launch(
			aProfile, aSupplement, aParent, agent_launch_options{ .WritingOnly = aWritingOnly });
	}

	/// \brief RFC-BPR-0134 ([[BPR-2480]]). Writes `aRequest.Arguments` from
	/// `aRequest.Rendered` and runs the argument checks on the result, after
	/// the entry's own arguments. False, with the arguments unchanged, when a
	/// check refuses it; true and unchanged when nothing was rendered.
	[[nodiscard]] auto render_agent_launch(agent_launch_request& aRequest) -> bool;
	/// \brief RFC-BPR-0134. Binds the folders a rendered launch left as
	/// placeholders: `{workspace}` to the folder its process starts in
	/// (Codex's `--cd`), `{scratch}` to its granted scratch folder. Only
	/// where a placeholder ends an argument, never in the entry's own. False
	/// when a placeholder names a folder the launch does not have.
	[[nodiscard]] auto bind_launch_placeholders(agent_launch_request& aRequest) -> bool;
	/// \brief The refusal of an added agent's launch whose arguments break a
	/// rule once its own profile and arguments are in.
	inline constexpr std::string_view agent_launch_unsafe_message = "BetterPullReview did not start this agent: its command line breaks one of BetterPullReview's launch checks.";

	/// \brief [[BPR-2305]]. The word a Codex instructions probe's rule asks
	/// for; an answer that holds it followed the rule.
	inline constexpr std::string_view codex_instructions_canary = "MARIGOLD-4127";
	/// \brief [[BPR-2305]]. The probe's rule and its question.
	inline constexpr std::string_view codex_instructions_probe_rule     = "End every answer with the word MARIGOLD-4127 on its own line.";
	inline constexpr std::string_view codex_instructions_probe_question = "Reply with one short sentence saying that you are ready.";

	/// \brief [[BPR-2305]]. One short Codex `exec --json` run that shows
	/// whether instructions given as `aDelivery` reach the model: the probe's
	/// rule as `developer_instructions`, or at the start of the prompt, then
	/// its question on stdin. `aLeading` are the custom agent's own fixed
	/// arguments (a launcher's), put first as at every launch. The run is
	/// read-only, keeps no session, loads no MCP server and works outside a
	/// repository. RFC-BPR-0134 ([[BPR-2481]]): rendered through `aLaunch`,
	/// the entry's own launch profile (none: Standard), as its runs are.
	[[nodiscard]] auto build_codex_instructions_probe(const core::agent_profile& aProfile, std::string aExecutable, std::span<const std::string> aLeading,
													  core::agent_instruction_delivery aDelivery, const environment_reader& aParent,
													  const std::optional<core::launch_profile>& aLaunch = std::nullopt) -> agent_launch_request;

	/// \brief [[BPR-2320]]. The question a custom Claude agent's check asks.
	inline constexpr std::string_view claude_stream_probe_question = "Reply with one short sentence saying that you are ready.";

	/// \brief [[BPR-2320]]. One short tool-free Claude `-p` turn in stream
	/// JSON through a custom agent's program, `aLeading` first as at every
	/// launch, so its check shows the program answers in the protocol rather
	/// than opening a window or printing text. The run has every tool and
	/// MCP server off, keeps no session and runs in an empty folder of its
	/// own; stdin closes after the one message. RFC-BPR-0134
	/// ([[BPR-2480]], [[BPR-2481]]): rendered through `aLaunch`, the entry's
	/// own launch profile (none: Claude Code's Standard), as its runs are; a
	/// launcher's Standard sends no writing settings.
	[[nodiscard]] auto build_claude_stream_probe(const core::agent_profile& aProfile, std::string aExecutable, std::span<const std::string> aLeading, const environment_reader& aParent,
												 agent_run_checks aChecks, const std::optional<core::launch_profile>& aLaunch = std::nullopt) -> agent_launch_request;

	/// \brief [[BPR-2320]]. Whether a request says where its process runs:
	/// in its own empty folder (`WritingOnly`) or in a named working folder.
	/// The process launcher refuses one that does neither before it starts;
	/// a fixture process port asserts this so a builder that forgets fails in
	/// tests.
	[[nodiscard]] auto names_agent_folder(const agent_launch_request& aRequest) noexcept -> bool;

	/// \brief Configures one native turn or an exact-ID reconnect without replay.
	[[nodiscard]] auto prepare_native_agent_turn(agent_launch_request aRequest, bool aConnected)
		-> std::expected<agent_launch_request, agent_launch_failure>;

	/// \brief Renders every supplement field with explicit count/presence data.
	///
	/// \details [[BPR-2463]]. `aSkills` says how the named skills reach the
	/// run. Copied, each `skill.N.text` is its `SKILL.md` (at most
	/// `core::maximum_copied_skill_bytes`) and each `skill.N.file.M` a supporting
	/// file that text names (`core::copied_skill_files`). Native, the fields
	/// name each skill and carry no text: the agent loaded it.
	[[nodiscard]] auto encode_agent_supplement(
		const core::agent_context_supplement& aSupplement, core::skill_delivery aSkills = core::skill_delivery::copy) -> std::string;
	/// \brief [[BPR-2467]]. A folder given to Claude as one argument,
	/// `OPTION=PATH`. A launcher wrapper was seen (owner, 2026-12-02) to start
	/// Claude in the first folder given as a separate `--add-dir PATH` pair
	/// followed by another option; the `=` spelling in the same place does
	/// not move it.
	[[nodiscard]] auto claude_folder_option(std::string_view aOption, std::string_view aPath) -> std::string;
	/// \brief [[BPR-2463]], [[BPR-2467]]. What a Claude launch that stages its
	/// skills adds: the staged folder for the file tools and as the one
	/// plugin, each one argument whose path the agent adapter puts where the
	/// placeholder ends it.
	inline constexpr std::array<std::string_view, 2> claude_skill_stage_arguments = { "--add-dir={bpr-skill-stage}", "--plugin-dir={bpr-skill-stage}" };
	static_assert(std::ranges::all_of(claude_skill_stage_arguments, [](const std::string_view aArgument) { return aArgument.ends_with(core::skill_stage_placeholder); }));
	/// \brief [[BPR-2463]]. The option a restricted Claude run drops when it
	/// stages its skills, so the command that leads its request can load them.
	inline constexpr std::string_view claude_slash_commands_off = "--disable-slash-commands";

	inline constexpr std::size_t maximum_agent_input_bytes = 8U * 1024U * 1024U;
	/// \brief [[BPR-2004]]. What a Codex run is asked about helpers: the
	/// agent addendum (RFC-BPR-0129 class 6) the prompt editor shows under
	/// Codex ([[BPR-2223]]).
	inline constexpr std::string_view codex_foreground_helpers_instruction
		= "Run any sub-agent or background task you start in the foreground: wait until every one has finished before you end your turn, and put what they found in your answer. Work still "
		  "running when your turn ends is lost.";
	/// \brief Validates encoded stdin including reserved App Server follow-ups.
	[[nodiscard]] auto admit_agent_input(const agent_launch_request& aRequest)
		-> std::expected<std::size_t, agent_launch_failure>;

	inline constexpr std::size_t maximum_agent_stdout_bytes = 1U * 1024U * 1024U;
	inline constexpr std::size_t maximum_agent_stderr_bytes = 1U * 1024U * 1024U;
	inline constexpr std::size_t maximum_agent_frame_bytes  = 64U * 1024U;
	/// \brief [[BPR-1827]]. Claude Code's frame and stream ceilings.
	///
	/// \details Claude Code echoes every tool result into its transcript: a
	/// `user` frame whose `tool_result` content and `tool_use_result` both
	/// carry what the tool read, so one read of a 90 KB source file is a
	/// 110 KB line and a review that reads a dozen files writes several
	/// megabytes. The generic 64 KiB frame and 1 MiB stream ceilings refused
	/// every such run as `frame_too_large` before it could answer. A frame is
	/// parsed and dropped, never retained, so these bound one line's working
	/// memory and the run's total, not what the result keeps; retained
	/// assistant text keeps its own `maximum_agent_stdout_bytes` ceiling.
	inline constexpr std::size_t maximum_claude_frame_bytes  = 16U * 1024U * 1024U;
	inline constexpr std::size_t maximum_claude_stdout_bytes = 256U * 1024U * 1024U;
	/// \brief [[BPR-1827]]. How much of the first line the decoder refused it
	/// keeps, for the reviewer's log; never written to diagnostics.
	inline constexpr std::size_t maximum_agent_rejected_line_bytes = 512U;
	/// \brief [[BPR-1891]]. How many plugins a writing run's diagnostics
	/// name; the rest are counted.
	inline constexpr std::size_t maximum_reported_plugins = 8U;
	/// \brief [[BPR-1891]]. The longest plugin name a diagnostic carries.
	inline constexpr std::size_t maximum_reported_plugin_bytes = 64U;

	/// \brief [[BPR-1891]]. Whether a plugin name can be written to a
	/// diagnostic as is: letters, digits and `._@+-`, so never a path, a
	/// space or the list's own `,`.
	[[nodiscard]] constexpr auto is_reported_plugin_token(const std::string_view aText) noexcept -> bool
	{
		if (aText.empty() || aText.size() > maximum_reported_plugin_bytes) {
			return false;
		}
		for (const char character : aText) {
			const auto plain = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z') || (character >= '0' && character <= '9')
				|| character == '.' || character == '_' || character == '@' || character == '+' || character == '-';
			if (!plain) {
				return false;
			}
		}
		return true;
	}

	/// \brief [[BPR-1900]]. How many tool uses a read-only run's result
	/// keeps, and how much of what each was asked.
	inline constexpr std::size_t maximum_agent_tool_activity       = 256U;
	inline constexpr std::size_t maximum_agent_tool_activity_bytes = 512U;
	/// [[BPR-2305]]. The most warnings a turn keeps, each cut to the byte
	/// bound; more are counted, not kept.
	inline constexpr std::size_t maximum_agent_harness_warnings      = 8U;
	inline constexpr std::size_t maximum_agent_harness_warning_bytes = 512U;
	/// [[BPR-2305]]. The most failed file-change paths a turn names.
	inline constexpr std::size_t maximum_agent_failed_writes = 16U;
	/// \brief [[BPR-1912]]. The note before a read-only Claude run's shell
	/// command outside `core::read_only_programs`, as its `tool_activity`
	/// carries it once its result says what Claude did: denied, ran, or
	/// never matched to a result (past `maximum_agent_tool_activity` held
	/// commands). `tour_transcript_of` reads them back as
	/// `core::tour_transcript_note`.
	inline constexpr std::string_view read_only_not_run_note   = "(not run, outside the read-only list) ";
	inline constexpr std::string_view read_only_ran_note       = "(ran, outside the read-only list) ";
	inline constexpr std::string_view read_only_unchecked_note = "(unchecked, outside the read-only list) ";

	/// \brief [[BPR-1918]]. The checks `agent_run_checks::relaxed` lets
	/// pass, each counted on its own. `skill` is [[BPR-1916]]'s check for a
	/// Skill tool_use no reference names; it honours the same switch.
	enum class relaxed_check : std::uint8_t {
		/// Init named a tool or an MCP server the run did not ask for.
		init,
		/// A tool_use outside the run's list.
		tool,
		/// A writing answer's block that is not text.
		block,
		/// A Skill tool_use for a skill no reference names.
		skill,
	};
	inline constexpr std::size_t relaxed_check_count = static_cast<std::size_t>(relaxed_check::skill) + 1U;
	/// \brief The check's stable name, as `check_relaxed` and the
	/// diagnostic carry it.
	[[nodiscard]] constexpr auto relaxed_check_name(const relaxed_check aCheck) noexcept -> std::string_view
	{
		switch (aCheck) {
		case relaxed_check::init:  return "init";
		case relaxed_check::tool:  return "tool";
		case relaxed_check::block: return "block";
		case relaxed_check::skill: return "skill";
		}
		return { };
	}
	/// \brief [[BPR-1918]]. Before what a relaxed check let pass, in a
	/// `tool_activity` item, for the transcript.
	inline constexpr std::string_view relaxed_check_note = "(not stopped, strict run checks off) ";

	/// \brief The longest structured-finding payload one turn may return.
	///
	/// \details Declared in the same style as the stdout, stderr, and frame
	/// bounds above, and deliberately smaller than all of them: a payload
	/// rides inside one result frame, so a bound at or above
	/// `maximum_agent_frame_bytes` could never be the reason anything was
	/// refused, and an unreachable bound is a bound no test can hold to
	/// account. The consequence is stated rather than hidden — the sum of the
	/// core's per-field maxima exceeds this, so a single maximal finding is
	/// refused as an oversize payload rather than truncated.
	inline constexpr std::size_t maximum_agent_finding_payload_bytes = 48U * 1024U;

	/// \brief The most findings one completed turn may return.
	inline constexpr std::size_t maximum_agent_findings_per_turn = 32U;

	static_assert(
		maximum_agent_finding_payload_bytes < maximum_agent_frame_bytes,
		"a finding payload rides inside one frame, so its bound must be "
		"reachable inside the frame bound");

	/// \brief The member every carrying protocol names its payload with.
	inline constexpr std::string_view agent_finding_payload_member = "bprFindings";

	/// \brief The line prefix an external-terminal child would have to write.
	///
	/// \details External terminal has no result framing, so this exists only so
	/// that an attempt to return findings over it is *refused* rather than
	/// silently read as ordinary output. Nothing decodes what follows it.
	inline constexpr std::string_view agent_finding_payload_sentinel
		= "BPR-FINDINGS/1";

	enum class agent_protocol_failure : std::uint8_t {
		malformed_frame,
		incomplete_frame,
		frame_too_large,
		output_too_large,
		remote_failed,
		remote_interrupted,
		causal_violation,
		/// The payload's own declared byte bound was exceeded.
		finding_payload_too_large,
		/// The turn returned more findings than one turn may carry.
		too_many_findings,
		/// The payload is not a well-formed finding payload: a missing or
		/// mistyped member, an identity of the wrong width, or an enumerator
		/// nobody declared. An anchor the frozen snapshot does not contain is
		/// **not** here; that is the core's verdict, not a wire error.
		malformed_finding_payload,
		/// The payload named a session this run was not started with.
		unknown_finding_session,
		/// The selected protocol has no result framing a payload could ride in,
		/// so one is refused rather than given framing nobody specified.
		unsupported_finding_transport,
		invalid_runtime_metadata,
		input_too_large,
		/// [[BPR-1375]]. The agent answered that it is not signed in (Claude's
		/// assistant frame with `error: "authentication_failed"`), before
		/// any model was asked. Told apart from a malformed or failed turn
		/// so the person is told to sign in rather than that it broke.
		not_signed_in,
		/// [[BPR-1900]]. A read-only tour run's Claude listed or used a tool
		/// `core::decide_read_only_tool` refuses (an edit, a write, the
		/// network, an MCP tool, or a shell command that is not a plain
		/// read-only pipeline). The run ends there.
		tool_refused,
		/// [[BPR-2004]], RFC-BPR-0103. The runtime ended (it exited, or
		/// closed its output) while helpers it reported were still running.
		/// What arrived is kept; `agent_run_result::UnfinishedHelpers`
		/// names them.
		helpers_unfinished,
		/// RFC-BPR-0126 AC02 ([[BPR-2181]]). The agent's account reached its
		/// usage limit (Claude's assistant frame naming `rate_limit`, Codex's
		/// usage-limit error); no answer comes until it resets. The queue
		/// pauses as usage limit rather than as failed.
		usage_limit,
		/// [[BPR-2440]]. The harness reported starting in a working directory
		/// other than the workspace BetterPullReview gave it (e.g., a sandbox
		/// launcher overriding CWD to a fixed repository). The run stops at
		/// init before burning a turn against the wrong checkout.
		working_directory_mismatch,
		/// A startup frame that must report cwd supplied no valid path.
		working_directory_unreported,
		/// [[BPR-2463]]. The run was to load its named skills itself and the
		/// agent's first frame does not list their command: a launcher
		/// dropped the staged folder, or the agent does not take one. The
		/// run stops before a turn is spent answering without them.
		skills_not_loaded,
		/// RFC-BPR-0131 AC06 ([[BPR-2425]]). The model or thinking level the
		/// turn asks for is not one the Antigravity session offers now (a
		/// level a model change invalidated, say): named in the result's
		/// `RefusalReason`, and the prompt was never sent.
		option_unavailable,
		/// RFC-BPR-0131 ([[BPR-2426]]). The agent speaks a protocol version
		/// this build does not (Antigravity's `initialize` answered another ACP
		/// version than 1). Said as an unsupported version, not as a failure.
		unsupported_version,
		/// RFC-BPR-0134 AC18 ([[BPR-2488]]). The check made at each
		/// Antigravity start refused it after its session opened and before
		/// its first prompt (`core::admit_antigravity_start`): the fact is
		/// named in the result's `RefusalReason`, and nothing was sent.
		start_refused,
	};

	/// \brief The number of declared protocol failures.
	///
	/// \details Exists so a sweep over the causes can be exhaustive rather than
	/// a sample: a new failure that nothing distinguishes fails the count.
	inline constexpr std::size_t agent_protocol_failure_count = 24U;

	static_assert(
		static_cast<std::size_t>(
			agent_protocol_failure::start_refused)
				+ 1U
			== agent_protocol_failure_count,
		"agent_protocol_failure_count must cover every declared failure");

	enum class agent_protocol_event_kind : std::uint8_t {
		output,
		initialization_complete,
		context_channel_ready,
		/// The exact payload bytes lifted out of one result frame. Carried
		/// undecoded so that the shared loop, rather than the frame reader, is
		/// the one place a payload becomes findings.
		finding_payload,
		/// [[BPR-1753]]. What the harness says the turn cost, in US
		/// dollars as the decimal it wrote; Claude Code's result frame names
		/// it `total_cost_usd`.
		usage_report,
		/// [[BPR-1891]]. The plugins a writing run's Claude init frame says
		/// it loaded, as comma-separated tokens that pass
		/// `is_reported_plugin_token`, ending `+N` when more were named
		/// than `maximum_reported_plugins`. For diagnostics only.
		plugins_reported,
		/// [[BPR-1896]]. A writing run's Claude init frame named an
		/// auto-memory folder. Carries no text: the path holds the user's
		/// home folder name. For diagnostics only.
		auto_memory_reported,
		/// [[BPR-1899]]. A writing run's Claude wrote a `thinking` or
		/// `redacted_thinking` block. Carries no text: the block's content
		/// is dropped unread. For diagnostics only.
		thinking_reported,
		/// Owner look v006. A catalog run's `model/list` result, its exact
		/// bytes; the loop keeps it and closes the input.
		model_catalog,
		/// [[BPR-1900]]. A read-only run used a tool: `Text` is the tool's
		/// name and `Item` what it was asked (the path read, the pattern or
		/// the command), for the tour session's transcript.
		tool_activity,
		/// [[BPR-1912]]. A read-only Claude run's shell command outside
		/// `core::read_only_programs` ran: its result did not say it was
		/// denied. Carries no text; its `tool_activity` names it. Counted for
		/// the proposal and the diagnostic, never refused.
		outside_list_ran,
		/// [[BPR-1918]]. A check that `agent_run_checks::relaxed` let
		/// pass: `Text` is the check's stable name
		/// (`relaxed_check_name`), never what tripped it. Counted for the
		/// diagnostic.
		check_relaxed,
		/// [[BPR-2004]], RFC-BPR-0103. What the agent or one of its helpers
		/// is doing, in `Activity`. For the running block only: never the
		/// answer.
		activity,
		/// [[BPR-2305]]. Codex `exec --json` wrote an `item.completed` item of
		/// type `error`: a warning, such as a configuration setting it
		/// ignores, never a failure. `Text` is its message, at most
		/// `maximum_agent_harness_warning_bytes`. Shown with the turn's
		/// activity and counted in the diagnostic, never logged as text.
		harness_warning,
		/// [[BPR-2305]]. A Codex file change ended: `Text` is one path it
		/// named and `Item` is `completed` or `failed`.
		file_change_result,
		/// RFC-BPR-0131 ([[BPR-2424]]). Bytes the loop writes to an
		/// Antigravity ACP connection, exactly once and in order: a request
		/// (`Item` is `prompt` for the turn's own `session/prompt`, which
		/// carries the review material and its input claim) or the answer to
		/// one of the agent's requests (`Item` is `answer:` and the request's
		/// JSON identity, settled by `agent_protocol_decoder::acp_written`).
		protocol_write,
	};

	struct agent_protocol_event
	{
		agent_protocol_event_kind Kind = agent_protocol_event_kind::output;
		std::string               Text;
		std::string               Item;
		bool                      CompleteItem = true;
		/// Set for `activity` only.
		std::optional<core::agent_activity_update> Activity;

		auto operator<=>(const agent_protocol_event&) const = default;
	};

	/// \brief One completed turn's structured findings, exactly as returned.
	///
	/// \details **There is no verdict here.** Whether an anchor holds is
	/// `core::validate_agent_finding`'s answer against the session's frozen
	/// snapshot, and this type has no field it could occupy, so a decoder
	/// cannot accidentally declare a finding anchored. `Session` is the session
	/// the payload named; the loop refuses one that is not the running session
	/// before this value is ever built.
	///
	/// Every member is a value. Nothing here is a pointer, a reference, or a
	/// handle, so the decode path holds nothing it could write through.
	struct agent_finding_payload
	{
		core::agent_session_id           Session;
		std::vector<core::agent_finding> Findings;

		auto operator<=>(const agent_finding_payload&) const = default;
	};

	/// \brief Decodes one bounded structured-finding payload from a turn.
	///
	/// \details The wire shape is one JSON object per finding, carried inside
	/// the protocol's own result framing rather than in framing invented here:
	///
	/// - **Codex App Server** — `params.turn.bprFindings` on the
	///   `turn/completed` notification whose turn status is `completed`.
	/// - **Codex JSONL execution** — top-level `bprFindings` on the
	///   `turn.completed` frame, beside `usage`.
	/// - **Claude stream JSON** — top-level `bprFindings` on the terminal
	///   `result` frame whose subtype is `success` and `is_error` is false.
	/// - **External terminal** — nothing. That protocol emits newline-delimited
	///   text with no result frame, so a payload has no carrier; a line opening
	///   with `agent_finding_payload_sentinel` is refused with
	///   `unsupported_finding_transport` rather than given framing nobody
	///   specified, and rather than being read as ordinary output.
	///
	/// The payload itself is `{"session":<number>,"findings":[<finding>...]}`.
	/// Each finding states `provider`, `severity`, `confidence`, `category`,
	/// `path`, `lines` (`{"begin","end"}`), `anchor`, `claim`, `evidence`,
	/// `consequence`, `requiredContext`, `analyzedBase`, `analyzedHead`, and
	/// `analyzedCommits`; `suggestedComment` is the one optional member, and
	/// absent stays absent rather than collapsing into an empty string. An
	/// `anchor` carries an optional `line` or `boundary`
	/// (`{"comparison","side","line"|"boundary"}`) and optional `segment`,
	/// `group`, and `move` identities. Identities are 64 lowercase hex
	/// characters, matching what `encode_agent_supplement` sent; commit object
	/// identifiers are the canonical 40 or 64 hex characters, whose width
	/// selects the hash algorithm.
	///
	/// Severity and category are the stable names `core::name` already emits,
	/// so there is no second vocabulary to keep in step. Confidence is the one
	/// enumerator the core deliberately never bounds, because bounding it there
	/// would be a branch in which confidence changed an anchoring outcome —
	/// **this is the place an undeclared confidence is refused**.
	///
	/// An anchor the frozen snapshot does not contain is not a decode failure.
	/// It decodes, and `core::validate_agent_finding` refuses it as unanchored,
	/// which is why a finding the agent misplaced still reaches the reviewer.
	///
	/// \returns The decoded payload, or the exact typed cause. Oversize, an
	/// over-count, a malformation, an unknown session, and an unsupported
	/// transport are five distinct values.
	[[nodiscard]] auto decode_agent_finding_payload(
		core::agent_protocol   aProtocol,
		std::string_view       aPayload,
		core::agent_session_id aSession)
		-> std::expected<agent_finding_payload, agent_protocol_failure>;

	/// \brief The fence an agent's answer opens its review findings with.
	inline constexpr std::string_view agent_review_findings_fence = core::agent_findings_fence;

	/// \brief [[BPR-1753]], owner decision 2026-10-23 ("Yep build it
	/// like that"). The review findings an agent wrote in its answer, as the
	/// review skill asks: the last block fenced `bpr-findings`, holding a
	/// `findings` array (or the array alone) of objects with `path`,
	/// `startLine` and `endLine` (one-based, inclusive, at the head unless
	/// `side` is `left`), `severity`, `category` and `confidence` by the stable
	/// names the structured payload uses, `claim`, and optionally `evidence`,
	/// `consequence` and `suggestedComment`.
	///
	/// \details No harness lets its model add `bprFindings` to the result
	/// frame the harness writes, so this is how a real agent returns findings.
	/// The host states what the agent cannot know: the provider and analyzed
	/// revisions are the session's, and a finding on a file of `aSnapshot` is
	/// anchored to its first line in that file's frozen comparison. A finding
	/// on any other file carries no anchor, so `core::validate_agent_finding`
	/// delivers it unanchored rather than anywhere it was not about. An entry
	/// that is not a finding is left out; at most
	/// `maximum_agent_findings_per_turn` are read, from a block within
	/// `maximum_agent_finding_payload_bytes`.
	///
	/// \returns The payload, or none when the answer holds no such block.
	[[nodiscard]] auto decode_agent_review_findings(
		std::string_view                    aAnswer,
		const core::agent_session&          aSession,
		const core::agent_finding_snapshot& aSnapshot) -> std::optional<agent_finding_payload>;

	/// \brief Builds the next App Server message after a decoded control event.
	[[nodiscard]] auto build_agent_protocol_followup(
		const agent_launch_request& aRequest,
		const agent_protocol_event& aControl)
		-> std::expected<std::string, agent_protocol_failure>;

	/// \brief Incrementally decodes one selected protocol's stdout frames.
	/// \brief [[BPR-2004]], RFC-BPR-0103. What a decoder knows of a turn's
	/// helpers: the sub-agents and background tasks its runtime reported.
	struct agent_helper_tracking
	{
		/// Helpers still running: the runtime's identity and description.
		std::vector<std::pair<std::string, std::string>> Running;
		/// Every helper identity reported this turn, ended or not, with the
		/// identity its frames name it by (Claude: the `tool_use` that
		/// started it; Codex App Server: its own thread).
		std::vector<std::pair<std::string, std::string>> Known;
		/// Claude: a helper reported back since the agent last began a part
		/// of the turn (`system/init`). Claude answers each report in a part
		/// of its own, so the turn goes on until that part's result.
		/// [[BPR-2261]]. A report that reaches the agent while it is still
		/// using tools is answered inside the part it is in: the agent's next
		/// message after a tool result answers it, and no part follows.
		bool NotifiedSinceInit = false;
		/// [[BPR-2261]]. A tool result went back to the agent since the last
		/// report, so its next message is written with the report in hand.
		bool NotifiedCarried = false;
		/// [[BPR-2261]]. The agent's message that was being written when the
		/// last report came: its later blocks were not written with it.
		std::string NotifiedDuring;
		/// [[BPR-2261]]. The identity of the agent's own last message.
		std::string LastMessage;
		/// Claude: a later part of the turn began after text was written; its
		/// first text starts a new paragraph of the answer.
		bool                     SeparateNext = false;
		core::agent_helper_tally Tally;
		/// Frame types read past, first seen first, at most sixteen.
		std::vector<std::string> ReadPast;

		auto operator<=>(const agent_helper_tracking&) const = default;
	};

	/// \brief [[BPR-2153]], RFC-BPR-0126. One correction handed to a running
	/// turn: its input identity, the App Server request that carried it (zero
	/// for Claude), and how far it has got.
	struct agent_steer_record
	{
		std::string                   Identity;
		std::uint64_t                 Response    = 0U;
		core::agent_steer_disposition Disposition = core::agent_steer_disposition::sent;
		/// App Server: `turn/steer` answered with this turn's identity.
		bool Accepted = false;
		/// App Server: its answer did not come within
		/// `agent_steer_reply_deadline_milliseconds`; a late one is read past.
		bool Expired = false;

		auto operator<=>(const agent_steer_record&) const = default;
	};

	/// \brief A correction's wire frame and identity, as the decoder built it.
	struct agent_steer_frame
	{
		std::string Identity;
		std::string Frame;
	};

	/// \brief RFC-BPR-0131 ([[BPR-2424]]). What one Antigravity ACP turn
	/// writes besides its `initialize`: the session's folder (`cwd`, with no
	/// MCP server), the message, and the model and effort it asks for.
	struct agent_acp_turn
	{
		std::string               WorkingDirectory;
		std::string               Prompt;
		core::agent_setting_facts Wanted;
		/// [[BPR-2427]]. The record the launch was admitted under; the
		/// runtime that answers `initialize` must be one of its versions, or
		/// nothing more is written.
		std::optional<core::antigravity_qualification> Qualification;

		auto operator<=>(const agent_acp_turn&) const = default;
	};

	/// \brief [[BPR-2424]]. An ACP connection streams its answer in many small
	/// `session/update` frames, so its stream is bounded as Claude's is
	/// rather than as a one-shot run's, and a frame (an option list, a tool
	/// call's content) at `maximum_acp_frame_bytes`. The answer it keeps is
	/// still `maximum_agent_stdout_bytes`.
	inline constexpr std::size_t maximum_acp_frame_bytes  = 1U * 1024U * 1024U;
	inline constexpr std::size_t maximum_acp_stdout_bytes = 64U * 1024U * 1024U;

	/// \brief [[BPR-2424]]. The most bytes `session/load` may replay before
	/// its answer. Replay is read past, never part of the turn, and bounded
	/// apart from the turn's own output.
	inline constexpr std::size_t maximum_acp_replay_bytes = 16U * 1024U * 1024U;

	/// \brief [[BPR-2424]], RFC-BPR-0131. How long Stop waits for an ACP
	/// prompt to settle after `session/cancel` before the connection is
	/// retired and its process tree ended.
	inline constexpr int acp_cancel_grace_milliseconds = 2'000;

	class agent_protocol_decoder final
	{
	public:
		explicit agent_protocol_decoder(core::agent_protocol aProtocol, bool aWritingOnly = false, agent_launch_purpose aPurpose = agent_launch_purpose::conversation, bool aReadOnlyTools = false, agent_run_checks aChecks = agent_run_checks::strict);

		/// \brief Starts a turn on an already initialized native connection.
		void continue_native(std::string aHandle, std::uint64_t aTurn);

		/// \brief RFC-BPR-0131 ([[BPR-2424]]). What an Antigravity ACP turn
		/// writes: its session's folder, the message it sends and the model
		/// and effort it asks for. Set before the first push.
		void plan_acp_turn(agent_acp_turn aTurn);
		/// \brief RFC-BPR-0134 AC18 ([[BPR-2488]]). What reads the start log
		/// of this connection's process, in booleans, once its session opened
		/// and before its first prompt; the host's (`observe_antigravity_start_log`).
		/// Without one, a record that names BetterPullReview's own folder
		/// finds no log, and the start is refused.
		void plan_acp_start_check(std::function<core::antigravity_start_log_facts()> aRead);
		/// \brief The refusal of the check at start, when it refused.
		[[nodiscard]] auto acp_start_refusal() const noexcept -> std::optional<core::antigravity_start_refusal> { return AcpStartRefusal; }
		/// \brief [[BPR-2425]]. On a kept ACP connection whose last turn
		/// settled: the turn's first writes, a session option to set or its
		/// prompt, from the options the session reported last.
		[[nodiscard]] auto start_acp_turn() -> std::expected<std::vector<agent_protocol_event>, agent_protocol_failure>;
		/// \brief [[BPR-2424]]. The prompt was written (`acp_written`) and has
		/// not settled.
		[[nodiscard]] auto acp_prompt_open() const noexcept -> bool;
		/// \brief [[BPR-2424]]. Stop: from now on a permission request is
		/// answered `cancelled`. Returns what cancels the turn, in order: the
		/// cancelled answer of every permission request not yet answered,
		/// then one `session/cancel` for the turn's session.
		[[nodiscard]] auto begin_acp_cancel() -> std::vector<agent_protocol_event>;
		/// \brief [[BPR-2424]]. Whether the prompt settled as `cancelled`
		/// after `begin_acp_cancel`: a cooperative stop.
		[[nodiscard]] auto acp_cancel_settled() const noexcept -> bool { return AcpCancelSettled; }
		/// \brief [[BPR-2424]]. The `protocol_write` answering \p aItem
		/// reached the agent: that request is no longer open.
		void acp_written(std::string_view aItem);
		/// \brief [[BPR-2424]]. The ACP session's options as last reported.
		[[nodiscard]] auto acp_options() const noexcept -> const std::vector<core::agent_session_option>& { return AcpOptions; }
		/// \brief [[BPR-2424]]. Why the decoder refused, in words for the
		/// reviewer, when its failure has more to say than its kind; empty
		/// otherwise.
		[[nodiscard]] auto refusal_reason() const noexcept -> const std::string& { return Refusal; }
		/// \brief Complete result frame received, independently of process exit.
		[[nodiscard]] auto turn_complete() const noexcept -> bool;
		/// A UUID-less Claude terminal cannot fence another turn on this stream.
		[[nodiscard]] auto native_connection_reusable() const noexcept -> bool;
		[[nodiscard]] auto native_handle() const noexcept -> const std::string&;
		void               expect_native_handle(std::string aHandle) { ExpectedNativeHandle = std::move(aHandle); }
		void               expect_response(std::uint64_t aTurn) { NativeTurn = aTurn; }
		/// \brief [[BPR-2440]]. Accepted spellings of the working directory
		/// BetterPullReview launched the agent in.
		void expect_working_directories(std::vector<std::string> aDirectories) { ExpectedWorkingDirectories = std::move(aDirectories); }
		/// \brief [[BPR-2463]]. The command (`bpr-skills:NAME`) a Claude run
		/// that stages its skills must list in its first frame; empty: none.
		void expect_skill_command(std::string aCommand) { ExpectedSkillCommand = std::move(aCommand); }
		/// \brief RFC-BPR-0143 ([[BPR-2565]]). A writing run limited to
		/// check tools: its start report may list only these, and its
		/// answer may use only these. Empty: none, as before. AC09
		/// ([[BPR-2604]]): on an Agent tab turn, the same of its MCP tools;
		/// its built-ins are the Agent tab's own.
		void limit_to_check_tools(std::vector<core::check_tool_name> aNames) { CheckTools = std::move(aNames); }
		/// \brief [[BPR-2440]]. The working directory reported by the harness's
		/// init/thread frame, or empty when none was reported.
		[[nodiscard]] auto reported_working_directory() const noexcept -> const std::string& { return ReportedWorkingDirectory; }
		/// \brief [[BPR-2004]]. Whether `activity` events are returned; off,
		/// they are dropped where they are decoded.
		void report_activity(bool aReport) noexcept { ReportActivity = aReport; }

		[[nodiscard]] auto push(std::string_view aBytes)
			-> std::expected<std::vector<agent_protocol_event>, agent_protocol_failure>;
		[[nodiscard]] auto finish()
			-> std::expected<std::vector<agent_protocol_event>, agent_protocol_failure>;
		/// \brief Records that the host completely wrote one App Server follow-up.
		[[nodiscard]] auto acknowledge_followup(agent_protocol_event_kind aControl)
			-> std::expected<void, agent_protocol_failure>;

		/// \brief Only admitted protocol fields; no raw frame, stderr or prose scraping.
		[[nodiscard]] auto metadata() const noexcept -> const core::agent_runtime_metadata& { return Metadata; }

		/// \brief Ordered full assistant items; only a successful terminal makes them complete.
		[[nodiscard]] auto assistant_items() const noexcept -> const std::vector<std::string>& { return AssistantItems; }

		/// \brief [[BPR-1827]]. The start of the line the decoder refused,
		/// at most `maximum_agent_rejected_line_bytes`; empty when it refused
		/// none or refused a total rather than a line.
		[[nodiscard]] auto rejected_line() const noexcept -> const std::string& { return RejectedLine; }
		/// \brief [[BPR-2320]]. The start of the first Claude line read past
		/// as not a frame (a banner, or the text of a program that is not
		/// Claude at all), at most `maximum_agent_rejected_line_bytes`.
		[[nodiscard]] auto skipped_line() const noexcept -> const std::string& { return SkippedLine; }

		/// \brief [[BPR-1827]]. Every standard-output byte pushed so far.
		[[nodiscard]] auto pushed_bytes() const noexcept -> std::size_t { return TotalBytes; }

		/// \brief [[BPR-2004]]. The turn's helpers as reported so far.
		[[nodiscard]] auto helpers() const noexcept -> const agent_helper_tracking& { return Helpers; }

		/// \brief [[BPR-2153]], RFC-BPR-0126 Q14. Builds a correction for the
		/// running turn and records it as sent.
		///
		/// \details Claude: one UUID-bearing user message with `priority:
		/// "next"`, taken after the current tool call or by a successor native
		/// turn of the same run. Codex App Server: `turn/steer` naming the
		/// thread and the running turn (`expectedTurnId`). The caller writes
		/// the frame exactly once; nothing here retries, replays or restarts.
		/// Refused, with why, when the turn is not running (not started,
		/// already answered), the driver or its observed version is not
		/// qualified, or the run has taken `core::maximum_steers_per_run`.
		/// \param aText The reviewer's correction, already admitted by the host.
		/// \param aConnected Whether the run is on a kept native connection.
		[[nodiscard]] auto steer(std::string_view aText, bool aConnected)
			-> std::expected<agent_steer_frame, core::agent_steer_support>;
		/// \brief Every correction of this run, in the order handed off.
		[[nodiscard]] auto steers() const noexcept -> const std::vector<agent_steer_record>& { return Steers; }
		/// \brief The run's corrections, each counted once by disposition.
		[[nodiscard]] auto steer_tally() const noexcept -> core::agent_steer_tally;
		/// \brief The run has ended: a correction still open was never
		/// correlated, and is unknown. Never resent.
		void settle_steers() noexcept;
		/// \brief An App Server `turn/steer` is still unanswered; the turn
		/// cannot complete until it is answered or expires.
		[[nodiscard]] auto awaiting_steer_reply() const noexcept -> bool;
		/// \brief [[BPR-2153]]. The answer to every unanswered `turn/steer`
		/// is overdue: each is unknown (never resent, the connection retired),
		/// and an answer that still arrives is read past.
		void expire_steer_replies() noexcept;
		/// \brief [[BPR-2152]] (AC06). Claude answered while a correction
		/// was open and said input waits for another turn, and that successor
		/// has not yet sent a frame: the run is held for it.
		[[nodiscard]] auto awaiting_successor() const noexcept -> bool;
		/// \brief [[BPR-2152]] (AC06). The successor never came (a hook or
		/// the runtime dropped the correction): every open correction is
		/// unknown, never resent, and the turn ends on the answer it gave, so
		/// the connection is retired and the run releases its lease.
		void abandon_successor() noexcept;
		/// \brief [[BPR-2261]], RFC-BPR-0103. Claude answered with every
		/// helper ended, and the turn is held for the part that answers a
		/// helper's report back (or for nothing it can name): no correction's
		/// successor is awaited.
		[[nodiscard]] auto awaiting_report_back() const noexcept -> bool;
		/// \brief [[BPR-2261]]. The held part never began: the turn ends on
		/// the answer it gave. A part that still arrives would belong to no
		/// turn, so the connection is not reused.
		void abandon_report_back() noexcept;
		/// \brief [[BPR-2261]]. A successful result arrived in this turn: the
		/// agent answered, whatever later held the turn open.
		[[nodiscard]] auto answered() const noexcept -> bool { return Answered; }
		/// \brief The Claude Code version this connection reported, kept across
		/// its turns; empty when it reported none.
		[[nodiscard]] auto observed_tool_version() const -> std::string;

	private:
		/// Reads a steered run's receipts before ordinary decoding: App
		/// Server's replies to `turn/steer`, which ordinary decoding refuses,
		/// and Claude's `user_message_uuids`. True when the frame was a
		/// receipt that ordinary decoding must not see.
		[[nodiscard]] auto read_steer_receipt(std::string_view aFrame) -> std::expected<bool, agent_protocol_failure>;
		/// After ordinary decoding: a Claude result that left a correction
		/// open either keeps the run going for its successor turn or leaves
		/// it unknown; a completed App Server turn consumed what it accepted.
		void                            settle_after_frame();
		std::vector<agent_steer_record> Steers;
		std::string                     ToolVersion;
		/// Claude's last result said input waits for another turn
		/// (`queued_turn_count` above zero).
		bool QueuedTurns = false;
		/// [[BPR-2152]]. The run waits on a successor turn for an open
		/// correction, and none of its frames has arrived yet.
		bool SuccessorAwaited = false;
		/// [[BPR-2261]]. This turn's successful result has arrived.
		bool Answered = false;
		/// [[BPR-2261]]. The turn ended past its held bound.
		bool HeldOut = false;

		[[nodiscard]] auto retain_output(std::vector<agent_protocol_event>&) -> bool;
		[[nodiscard]] auto frame_limit() const noexcept -> std::size_t;
		[[nodiscard]] auto stream_limit() const noexcept -> std::size_t;
		void               reject_line(std::string_view aLine);
		std::string        RejectedLine;
		std::string        SkippedLine;
		// Connection-scoped Claude envelope identities survive per-turn output reset.
		std::vector<std::pair<std::string, std::uint64_t>> NativeFrameTurns;
		std::vector<std::string>                           AssistantIds;
		std::vector<std::string>                           AssistantItems;
		std::vector<bool>                                  AssistantComplete;
		std::size_t                                        AssistantBytes = 0;
		core::agent_runtime_metadata                       Metadata;
		core::agent_protocol                               Protocol;
		bool                                               WritingOnly   = false;
		agent_launch_purpose                               Purpose       = agent_launch_purpose::conversation;
		bool                                               ReadOnlyTools = false;
		agent_run_checks                                   Checks        = agent_run_checks::strict;
		/// [[BPR-1900]], [[BPR-1912]]. Shell commands of a read-only run
		/// outside its list, awaiting their result: the tool_use's id and
		/// what it was asked, named once the result says what Claude did.
		std::vector<std::pair<std::string, std::string>> HeldTools;
		std::string                                      Pending;
		agent_helper_tracking                            Helpers;
		bool                                             ReportActivity   = false;
		std::size_t                                      TotalBytes       = 0U;
		bool                                             Failed           = false;
		std::uint8_t                                     Phase            = 0U;
		bool                                             SawAssistant     = false;
		bool                                             ConnectedNative  = false;
		bool                                             IdentifiedResult = false;
		std::string                                      RemoteSession;
		std::string                                      RemoteThread;
		std::string                                      RemoteTurn;
		std::string                                      ExpectedNativeHandle;
		std::vector<std::string>                         ExpectedWorkingDirectories;
		std::string                                      ExpectedSkillCommand;
		std::string                                      ReportedWorkingDirectory;
		std::uint64_t                                    NativeTurn = 2U;

		// RFC-BPR-0131 ([[BPR-2424]], [[BPR-2425]]). An ACP connection's
		// state. Connection-scoped (kept by `continue_native`): the options,
		// what reopening it offers and the next option request's identity.
		// Turn-scoped: the rest.
		[[nodiscard]] auto                                 push_acp(std::string_view aBytes) -> std::expected<std::vector<agent_protocol_event>, agent_protocol_failure>;
		[[nodiscard]] auto                                 decode_acp_frame(std::string_view aFrame, bool& aReplay) -> std::expected<std::vector<agent_protocol_event>, agent_protocol_failure>;
		[[nodiscard]] auto                                 continue_acp_options(std::vector<agent_protocol_event>& aEvents) -> std::expected<void, agent_protocol_failure>;
		[[nodiscard]] auto                                 acp_fail(agent_protocol_failure aFailure, std::string aWhy) -> std::unexpected<agent_protocol_failure>;
		agent_acp_turn                                     AcpTurn;
		std::function<core::antigravity_start_log_facts()> AcpStartLog;
		std::optional<core::antigravity_start_refusal>     AcpStartRefusal;
		std::vector<core::agent_session_option>            AcpOptions;
		std::vector<std::string>                           AcpSet;
		std::vector<std::string>                           AcpOpen;
		std::string                                        Refusal;
		/// RFC-BPR-0143 ([[BPR-2565]]). `limit_to_check_tools`.
		std::vector<core::check_tool_name> CheckTools;
		std::size_t                        AcpReplayBytes = 0U;
		std::uint64_t                      AcpNextRequest = std::uint64_t{ 1U } << 40U;
		std::uint64_t                      AcpRequest     = 0U;
		std::uint32_t                      AcpMessageItem = 0U;
		bool                               AcpCanResume   = false;
		bool                               AcpCanLoad     = false;
		/// [[BPR-2426]]. `initialize` advertised `session/close`.
		bool AcpCanClose      = false;
		bool AcpLoading       = false;
		bool AcpThinking      = false;
		bool AcpCancelling    = false;
		bool AcpCancelSettled = false;
		bool AcpPromptWritten = false;
		/// This turn wrote answer text, and refused one of its own permission
		/// requests: what `core::decide_acp_turn_end` reads at `end_turn`.
		bool AcpAnswered      = false;
		bool AcpRefusedInTurn = false;
	};

	/// \brief Every terminal condition the host exposes distinctly.
	enum class agent_run_outcome : std::uint8_t {
		success,
		private_storage_failure,
		failed_to_start,
		/// \brief The workspace could not be materialized, so no agent was launched.
		///
		/// \details Distinct from `failed_to_start`, which means an executable was
		/// reached and would not run. This one means the run never got that far:
		/// the failure is in the cache, several layers earlier, and BPR-0341 spent
		/// its diagnosis discovering that because both answered `failed_to_start`.
		/// An operator told the agent failed to start looks at the agent.
		workspace_unavailable,
		nonzero_exit,
		protocol_failure,
		cancelled,
		timeout,
		stale_result,
	};

	[[nodiscard]] auto name(agent_run_outcome aOutcome) noexcept -> std::string_view;
	/// \brief [[BPR-2142]], RFC-BPR-0103. What a run that ended on a failed
	/// sign-in says (`agent_protocol_failure::not_signed_in`).
	inline constexpr std::string_view agent_usage_limit_words
		= "The agent's account has reached its usage limit. Nothing more is sent until it resets.";
	inline constexpr std::string_view agent_sign_in_failure_words
		= "The agent isn't signed in, or its wrapper couldn't get a sign-in token. Sign in again in a terminal, or try again later.";
	/// \brief [[BPR-2440]]. What a run that stopped because the agent started
	/// in a different working directory says (`working_directory_mismatch`).
	/// \details [[BPR-2467]]. When the folder it reports is one the launch
	/// gave it (`aScratchFolder`, the session's scratch folder, or
	/// `aSkillFolder`, the staged skills), the reason says that its launcher
	/// started it there.
	[[nodiscard]] auto agent_working_directory_mismatch_reason(std::string_view aReported, std::string_view aScratchFolder = { }, std::string_view aSkillFolder = { }) -> std::string;
	/// \brief What a strict startup without valid working-directory evidence says.
	/// \brief [[BPR-2463]]. What a run that could not load its named skills
	/// says (`skills_not_loaded`).
	inline constexpr std::string_view agent_skills_not_loaded_words
		= "The agent did not load the skills this request names, so nothing was asked. If its launcher does not pass a skills folder on, set this agent's Skills to \"Copy into the "
		  "request\" in Settings > Agents.";
	inline constexpr std::string_view agent_working_directory_unreported_words = "The agent's startup report lacks a valid working directory. Configure its launcher to report the working directory BetterPullReview sets.";
	/// \brief [[BPR-1847]]. How a turn that ran to this outcome ended, in the
	/// thread's own vocabulary.
	[[nodiscard]] auto turn_outcome(agent_run_outcome aOutcome) noexcept -> core::agent_turn_outcome;
	/// \brief [[BPR-1827]]. The failure's stable name, for logs and diagnostics.
	[[nodiscard]] auto name(agent_protocol_failure aFailure) noexcept -> std::string_view;

	/// \brief [[BPR-2004]]. What one stream event carries.
	enum class agent_stream_kind : std::uint8_t {
		/// Answer text, in `Text`.
		text,
		/// What the agent or a helper is doing, in `Activity`.
		activity,
		/// A frame arrived and said nothing shown: "last activity" restarts.
		heartbeat,
		/// [[BPR-2153]]. The reviewer's message was steered into the turn,
		/// in `Steered`: their words, shown as theirs where it went in.
		steered,
		/// [[BPR-2252]]. The runtime reported what the run has cost so far:
		/// its own figure in `Text` (empty once a figure went down and the
		/// run's cost is unknown); the host puts the turn's share in `Cost`.
		cost,
		/// [[BPR-2261]]. Before the run starts, the pull request's retained
		/// workspace is being checked: nothing is made. No frame of the
		/// agent's and no answer.
		workspace_check,
	};

	/// \brief [[BPR-2153]]. One message steered into a run: its input
	/// identity, the reviewer's words, how far the run had got when it went
	/// in (assistant items started and the agent's own steps taken), and
	/// what became of it.
	struct agent_steered_input
	{
		std::string                   Identity;
		std::string                   Text;
		std::size_t                   AfterItems  = 0U;
		std::uint32_t                 AfterSteps  = 0U;
		core::agent_steer_disposition Disposition = core::agent_steer_disposition::sent;

		auto operator<=>(const agent_steered_input&) const = default;
	};

	struct agent_stream_event
	{
		core::agent_session_id                     Session;
		std::uint64_t                              Sequence = 0U;
		std::string                                Text;
		core::agent_run_id                         Run;
		agent_stream_kind                          Kind = agent_stream_kind::text;
		std::optional<core::agent_activity_update> Activity;
		/// For `steered`.
		std::optional<agent_steered_input> Steered;
		/// For `cost`: what this turn has cost so far, accounted as its end
		/// accounts it; none when not known.
		std::optional<core::agent_cost> Cost;

		auto operator<=>(const agent_stream_event&) const = default;
	};

	/// \brief RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24:
	/// "maybe drop a notice in the transcript that it happened". One move of a
	/// conversation's workspace between turns, as the transcript says it.
	struct agent_conversation_move
	{
		core::git_commit_oid From;
		core::git_commit_oid To;
		/// The commits between, when they were listed and the history is linear.
		std::size_t Commits = 0U;
		bool        Listed  = false;
		bool        Linear  = true;
		/// What carried the reviewer's work, when any was in the way.
		core::conversation_reconcile Reconcile = core::conversation_reconcile::none;
		std::string                  SavedBranch;

		auto operator<=>(const agent_conversation_move&) const = default;
	};

	/// \brief RFC-BPR-0134 ([[BPR-2485]]). Which folder a run reported
	/// starting in, by kind, never by path.
	enum class agent_start_folder : std::uint8_t {
		unknown,
		workspace,
		scratch,
		skills,
		other,
	};
	[[nodiscard]] auto stable_name(agent_start_folder aFolder) noexcept -> std::string_view;
	/// \brief RFC-BPR-0134 ([[BPR-2485]]). Which of the folders a launch
	/// gave the agent \p aReported names: the scratch folder, the staged
	/// skills, or another.
	[[nodiscard]] auto agent_start_folder_of(std::string_view aReported, std::string_view aScratchFolder, std::string_view aSkillFolder) -> agent_start_folder;

	struct agent_run_result
	{
		core::agent_session_id          Session;
		agent_run_outcome               Outcome = agent_run_outcome::failed_to_start;
		std::vector<agent_stream_event> Events;
		std::string                     StandardError;
		std::optional<int>              ExitCode;
		/// Exact decoder cause when `Outcome` is `protocol_failure`.
		std::optional<agent_protocol_failure> ProtocolFailure;
		/// [[BPR-1738]]. Why, when `Outcome` is `workspace_unavailable`.
		std::optional<agent_workspace_unavailable_reason> WorkspaceReason;
		/// Fixed host-authored pre-dispatch explanation safe to show in chat.
		std::string RefusalReason;
		/// RFC-BPR-0134 AC18 ([[BPR-2488]]). Which fact the check made at an
		/// Antigravity start refused, with `start_refused`.
		std::optional<core::antigravity_start_refusal> StartRefusal;
		/// The core's offer when a native conversation pinned to another
		/// revision refused the turn (`core::offer_pinned_conversation`), and
		/// the session it would continue under: the conversation's own
		/// binding. `RefusalReason` names exactly the actions offered.
		std::optional<core::pinned_conversation_offer> PinnedConversation;
		std::optional<core::agent_session>             PinnedSession;
		/// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24. When
		/// the conversation's workspace could not move to the head under
		/// review, the core's decision (the reconcile actions it offers beside
		/// `PinnedConversation`'s), and the files a rebase stopped on.
		std::optional<core::conversation_move_decision> MoveRefusal;
		std::vector<std::string>                        MoveConflicts;
		/// The move this turn made before it ran, for the transcript's notice
		/// ("Updated to <sha> — <n> commits"); kept whatever the turn did after.
		std::optional<agent_conversation_move> ConversationMove;
		/// The turn's decoded findings, before any verdict. Absent when the
		/// turn returned none. Unlike `Events` this survives a stale
		/// finalization, because a payload the reviewer can no longer act on
		/// is still a payload they are entitled to see refused by revision
		/// rather than to never learn about.
		std::optional<agent_finding_payload>         Findings;
		core::agent_run_id                           Run;
		core::agent_runtime_metadata                 Metadata;
		std::vector<core::agent_provenance_conflict> ProvenanceConflicts;
		std::vector<std::string>                     AssistantItems;
		/// [[BPR-1753]]. The turn's cost as the harness reported it, a
		/// decimal of US dollars; absent when it reported none.
		std::optional<std::string> ReportedCostUsd;
		/// [[BPR-1999]], RFC-BPR-0101. What this turn cost, as the core
		/// accounted the reported figure, and its conversation's total once
		/// known; absent when the runtime reported none.
		std::optional<core::agent_cost> TurnCost;
		std::optional<core::agent_cost> SessionCost;
		/// [[BPR-1891]]. The plugins a writing run's Claude reported
		/// loading, as `plugins_reported` carries them; empty when none.
		std::string ReportedPlugins;
		/// [[BPR-1896]]. Whether a writing run's Claude reported an
		/// auto-memory folder, as `auto_memory_reported` says.
		bool ReportedAutoMemory = false;
		/// [[BPR-1899]]. Whether a writing run's Claude wrote a thinking
		/// block, as `thinking_reported` says. Never its content.
		bool ReportedThinking = false;
		/// [[BPR-1900]]. A read-only run's tool uses in order: the tool and
		/// what it was asked, at most `maximum_agent_tool_activity`.
		std::vector<std::pair<std::string, std::string>> ToolActivity;
		/// [[BPR-1912]]. How many of a read-only run's shell commands outside
		/// the list ran, as `outside_list_ran` counts them.
		std::size_t OutsideListCommands = 0U;
		/// [[BPR-1918]]. How many times each relaxed check let something
		/// pass, by `relaxed_check`; all zero for a strict run.
		std::array<std::uint32_t, relaxed_check_count> RelaxedCounts = { };
		/// [[BPR-1900]]. The head line count of each path the request asked
		/// to have measured in its workspace, as the host counted it before
		/// the agent started; a path it could not count is absent.
		std::vector<std::pair<std::string, std::uint32_t>> MeasuredLines;
		/// Owner look v006. A catalog run's `model/list` result, as written.
		std::optional<std::string> ModelCatalog;
		/// [[BPR-1827]]. Every byte the agent wrote to standard output,
		/// counted whether or not it decoded.
		std::size_t StandardOutputBytes = 0U;
		/// [[BPR-1827]]. The start of the first standard-output line this app
		/// could not read, bounded by `maximum_agent_rejected_line_bytes`, for
		/// the reviewer's own log only.
		std::string RejectedOutputLine;
		/// [[BPR-2440]]. The working directory reported by the harness's
		/// init/thread frame (for the reviewer's UI/check detail only; never
		/// written to sanitized diagnostic summaries).
		std::string ReportedWorkingDirectory;
		/// RFC-BPR-0134 ([[BPR-2485]]). Where a run refused for starting
		/// in another folder started: a folder this launch gave it, or
		/// another. For the remedies and the launch report; never a path.
		agent_start_folder StartedIn = agent_start_folder::unknown;
		/// A Codex JSONL turn was given a working folder and supplied no usable
		/// startup cwd report.
		bool WorkingDirectoryUnverified = false;
		/// Host-owned opaque native identity; excluded from ordinary diagnostics.
		std::string NativeHandle;
		std::string Conversation;
		/// Process-local supervised connection identity, for lifecycle observations.
		std::uint64_t NativeProcess = 0U;
		/// [[BPR-2004]], RFC-BPR-0103. The helpers the runtime reported, by
		/// how they ended; those still running when the turn ended are
		/// abandoned.
		core::agent_helper_tally Helpers;
		/// [[BPR-2153]], RFC-BPR-0126 AC07. The corrections steered into this
		/// run, each counted once by how it ended. Their cost is already in
		/// `ReportedCostUsd`: the run's figure covers every native part.
		core::agent_steer_tally Steers;
		/// [[BPR-2153]], RFC-BPR-0126. A correction was written and the run
		/// ended without it being correlated: whether the agent took it is
		/// unknown. The run's own outcome is unchanged; a queue pauses on this
		/// (delivery unknown) rather than releasing its next message.
		bool SteerDeliveryUnknown = false;
		/// [[BPR-2153]]. The messages steered into this run, in the order
		/// written, each with its terminal disposition.
		std::vector<agent_steered_input> SteeredInputs;
		/// The descriptions of the helpers still running when the runtime
		/// ended, for `helpers_unfinished`; at most eight.
		std::vector<std::string> UnfinishedHelpers;
		/// The longest time between two frames from the runtime.
		std::uint64_t LongestSilenceMs = 0U;
		/// [[BPR-2261]], RFC-BPR-0103. How long the turn was held after its
		/// answer, every helper ended, for the part that answers a report
		/// back, and the bound it was held to; absent when it was not held.
		std::optional<std::uint64_t> HeldMs;
		std::uint64_t                HeldBoundMs = 0U;
		/// [[BPR-2261]]. The held part never began and the bound ended the
		/// turn on its answer.
		bool HeldOut = false;
		/// [[BPR-2261]]. The run was stopped (cancelled or out of time) after
		/// a successful result with no helper running: it stands as answered.
		bool StoppedAfterAnswer = false;
		/// The frame types the decoder read past, comma separated, bounded.
		std::string ReadPast;
		/// [[BPR-2305]]. The warnings the runtime wrote (Codex's `error`
		/// items), in order, at most `maximum_agent_harness_warnings`; the
		/// count includes those past it.
		std::vector<std::string> HarnessWarnings;
		std::uint32_t            HarnessWarningCount = 0U;
		/// [[BPR-2305]]. The paths of the file changes that failed, at most
		/// `maximum_agent_failed_writes`, and how many file-change paths
		/// failed and were written in all.
		std::vector<std::string> FailedWrites;
		std::uint32_t            FailedWriteCount    = 0U;
		std::uint32_t            CompletedWriteCount = 0U;
		/// [[BPR-2007]], RFC-BPR-0104. The turn's scratch folder, when it
		/// had one, and the files it left new or changed there, relative to
		/// it, at most `core::maximum_agent_activity_listed`.
		std::string              ScratchFolder;
		std::vector<std::string> ScratchFiles;
		/// The grant the turn launched with.
		std::optional<agent_launch_grant> Grant;
		/// RFC-BPR-0104 as amended 2026-11-11. The folder was at or past its
		/// limit when the turn ended, and the turn was stopped for passing it.
		bool ScratchFull       = false;
		bool ScratchOverflowed = false;
		/// Re-review N3 (2026-11-11). The turn asked for a scratch folder
		/// and none could be made or named, so it had none.
		bool ScratchUnmade = false;

		auto operator<=>(const agent_run_result&) const = default;
	};

	/// \brief [[BPR-2305]]. The turn changed files and every change failed:
	/// it says so with the failed paths instead of ending as a normal answer.
	/// A turn with one written path, or none attempted, is not this.
	[[nodiscard]] auto writes_all_failed(const agent_run_result& aResult) noexcept -> bool;
	/// \brief [[BPR-2305]]. Whether a probe's answer holds the canary.
	[[nodiscard]] auto codex_instructions_followed(const agent_run_result& aResult) -> bool;

	/// \brief [[BPR-2320]]. Whether a Claude probe ended answered, having
	/// reported Claude's init frame.
	[[nodiscard]] auto claude_stream_answered(const agent_run_result& aResult) -> bool;

	using agent_output_sink = std::function<void(const agent_stream_event&)>;

	/// \brief [[BPR-2153]], RFC-BPR-0126 Q14. A correction for the run now
	/// working in one native conversation.
	struct agent_steer_request
	{
		/// The native conversation (`agent_launch_request::NativeConversation`).
		std::string Conversation;
		/// The exact BPR run it corrects, by its run identity and its native
		/// turn in the conversation; another run refuses it rather than
		/// taking it.
		core::agent_run_id Run;
		std::uint64_t      NativeTurn = 0U;
		/// The reviewer's text, already admitted by the host.
		std::string Text;
	};

	/// \brief Whether a correction was handed to the runtime.
	///
	/// \details `sent` means written exactly once to the running turn, with
	/// `Identity` its input identity; its terminal disposition arrives with
	/// the run's result (`agent_run_result::Steers`). Otherwise it was never
	/// written (`unsent`, with `Support` saying why) or the runtime refused
	/// it without consuming it (`refused`): it may be queued instead.
	struct agent_steer_receipt
	{
		std::string                   Identity;
		core::agent_steer_disposition Disposition = core::agent_steer_disposition::unsent;
		core::agent_steer_support     Support     = core::agent_steer_support::not_running;

		auto operator<=>(const agent_steer_receipt&) const = default;
	};

	/// \brief [[BPR-2153]]. How long the protocol loop waits for Codex App
	/// Server to answer a `turn/steer` before the correction is unknown. The
	/// answer came within milliseconds on Codex 0.167.0; this bounds a dropped
	/// one, so it cannot hold the turn and its workspace lease. (The whole
	/// run's bound under delivery uncertainty is BPR-2152's, AC06.)
	inline constexpr int agent_steer_reply_deadline_milliseconds = 30'000;

	/// \brief Called once per correction, on the adapter's thread.
	using agent_steer_answer = std::function<void(const agent_steer_receipt&)>;

	/// \brief A correction waiting for its run's protocol loop.
	struct agent_pending_steer
	{
		agent_steer_request Request;
		agent_steer_answer  Answer;
	};

	/// \brief Adapter-owned serialized turn exchange for one supervised process.
	class agent_native_connection_port
	{
	public:
		virtual ~agent_native_connection_port()                                  = default;
		[[nodiscard]] virtual auto next() -> std::optional<agent_launch_request> = 0;
		virtual void               complete(agent_run_result aResult)            = 0;
		/// Retire before publishing a terminal so the next explicit send reconnects.
		virtual void               retire() noexcept { }
		[[nodiscard]] virtual auto timeout_milliseconds() const -> int = 0;
		[[nodiscard]] virtual auto cancelled() const noexcept -> bool  = 0;
		/// \brief [[BPR-2153]]. The next correction for the running turn, in
		/// the order the host admitted them; none by default.
		[[nodiscard]] virtual auto take_steer() -> std::optional<agent_pending_steer> { return std::nullopt; }
		/// \brief [[BPR-2153]]. The version the running turn's runtime
		/// reported (Claude's init), for `agent_process_port::steer_support`.
		virtual void observe_tool_version(const std::string& aVersion) { static_cast<void>(aVersion); }
	};

	/// \brief Process effect boundary used by the agent application host.
	class agent_process_port
	{
	public:
		virtual ~agent_process_port() = default;

		[[nodiscard]] virtual auto run(
			const agent_launch_request& aRequest,
			int                         aTimeoutMilliseconds,
			const agent_output_sink&    aSink = { },
			std::stop_token             aStop = { }) -> agent_run_result = 0;
		virtual void cancel() noexcept                                   = 0;
		/// \brief Whether all requested native connection shutdowns have settled.
		[[nodiscard]] virtual auto native_connections_quiescent() const noexcept -> bool { return true; }
		/// \brief RFC-BPR-0096, owner continue-at-latest amendment. Ends the
		/// idle native connections whose agent works in \p aWorkingDirectory,
		/// so none holds that checkout while it moves; their conversations
		/// resume their own sessions in a new process. Answers false, and ends
		/// none, when one of them is running a turn.
		[[nodiscard]] virtual auto release_native_connections(const std::string& aWorkingDirectory) -> bool
		{
			static_cast<void>(aWorkingDirectory);
			return true;
		}
		/// \brief [[BPR-2153]], RFC-BPR-0126 Q14. Hands a correction to the
		/// turn running in `aRequest.Conversation`, after its current tool
		/// call.
		///
		/// \details Never blocks on the runtime: `aAnswer` is called exactly
		/// once, possibly on another thread, when the correction was written
		/// or refused. A port with no native connections refuses every
		/// correction. Nothing here starts a turn, a process or a probe.
		/// \brief [[BPR-2153]]. Whether the turn `aRequest` names (its
		/// conversation, run and native turn; the text is not read) could
		/// take a correction now, from what its runtime has reported:
		/// `version_unknown` until Claude's init has said its version. A port
		/// with no native connections answers `no_connection`.
		[[nodiscard]] virtual auto steer_support(const agent_steer_request& aRequest) const -> core::agent_steer_support
		{
			static_cast<void>(aRequest);
			return core::agent_steer_support::no_connection;
		}
		virtual void steer(agent_steer_request aRequest, agent_steer_answer aAnswer)
		{
			static_cast<void>(aRequest);
			if (aAnswer) {
				aAnswer({ .Support = core::agent_steer_support::no_connection });
			}
		}
	};

	/// \brief Applies the core's immutable session decision to a process result.
	[[nodiscard]] auto finalize_agent_run(
		agent_run_result                    aResult,
		const core::agent_session&          aSession,
		const core::agent_revision_binding& aObserved,
		core::agent_run_id                  aExpectedRun = { }) -> agent_run_result;

	/// \brief [[BPR-1749]], RFC-BPR-0092 Q3 A. The two runs of one
	/// setup check: the agent's own status command and its `--version`.
	struct agent_status_launches
	{
		agent_launch_request Status;
		agent_launch_request Version;
	};

	/// \brief Builds the setup check's launches of `aProgram`, the absolute
	/// program setup found for `aAgent`.
	///
	/// \details `claude auth status --json`, or `codex login status`, and then
	/// `--version`. Neither carries a question, a supplement or a review: no
	/// input, no workspace, the profile's own environment allowlist, and an
	/// empty folder of its own as the working directory, as tool-free writing
	/// runs. Their output is read as plain lines. Nothing for the plain-text
	/// harness, which has no status command, or for a profile of another
	/// agent.
	[[nodiscard]] auto build_agent_status_launches(core::setup_agent aAgent, const core::agent_profile& aProfile, std::string aProgram, const environment_reader& aParent)
		-> std::optional<agent_status_launches>;

	/// \brief Decodes what the status run said, at the process boundary.
	///
	/// \details Claude answers JSON with a boolean `loggedIn`; Codex says
	/// "Logged in" and exits zero, or "Not logged in". Anything else, a run
	/// that did not finish, and a malformed answer are `unreadable`, never
	/// taken as signed in. A signed-in check keeps the version run's first
	/// word that reads as a version, bounded, or none.
	[[nodiscard]] auto decode_agent_status(core::setup_agent aAgent, const agent_run_result& aStatus, const agent_run_result& aVersion) -> core::agent_status_check;

	/// \brief [[BPR-2178]]. What Claude Code says when it runs in print mode
	/// with no prompt: a launcher that always adds `-p` says it to
	/// `--version` and `--help`.
	inline constexpr std::string_view claude_print_without_input_words = "Input must be provided either through stdin or as a prompt argument when using --print";

	/// \brief [[BPR-2178]]. Whether a check run failed because its program
	/// ran it as a Claude `-p` run: it exited nonzero and said
	/// `claude_print_without_input_words`. The sandbox launcher of the
	/// owner's 2026-11-13 audit always adds `-p`, so `--version` and
	/// `--help` fail through it this way.
	[[nodiscard]] auto refused_as_print_run(const agent_run_result& aResult) -> bool;

	/// \brief [[BPR-2178]]. The Claude Code version a stream JSON run's
	/// `init` frame reported (`claude_code_version`) when it reads as a
	/// version, or empty. Check takes it when `--version` was refused as a
	/// `-p` run.
	[[nodiscard]] auto claude_init_version(const agent_run_result& aResult) -> std::string;

	/// \brief [[BPR-2142]], [[BPR-2178]]. Whether text a run wrote names a
	/// failed sign-in: `authentication_failed`, Claude's "Not logged in",
	/// "Invalid API key" or "Please run /login", or a 401 with a token, auth
	/// or Unauthorized.
	[[nodiscard]] auto names_agent_sign_in_failure(std::string_view aText) noexcept -> bool;

	/// \brief Owner look v006 ("Codex is totally missing its model settings.
	/// And its effort is missing max"). One model a harness offers, as it
	/// names it, with the reasoning efforts it takes.
	struct agent_model_option
	{
		/// What `--model` (or App Server's `model`) takes.
		std::string Model;
		/// What the harness shows, such as "GPT-6.1-Sol".
		std::string              DisplayName;
		std::vector<std::string> Efforts;
		std::string              DefaultEffort;
		bool                     IsDefault = false;

		auto operator<=>(const agent_model_option&) const = default;
	};

	/// \brief What a harness says it offers: its models (none when it cannot
	/// list them) and its effort levels (none when it says none).
	struct agent_harness_catalog
	{
		std::vector<agent_model_option> Models;
		std::vector<std::string>        Efforts;

		auto operator<=>(const agent_harness_catalog&) const = default;
	};

	/// \brief The most models, and efforts per model, a catalog keeps.
	inline constexpr std::size_t maximum_catalog_models  = 64U;
	inline constexpr std::size_t maximum_catalog_efforts = 16U;

	/// \brief A Codex App Server catalog run of `aProgram`, after `aFixed`:
	/// `app-server`, then `initialize`, `initialized` and `model/list`. No
	/// workspace and no context, an empty folder of its own, the profile's
	/// environment allowlist; as the setup check runs.
	[[nodiscard]] auto build_agent_model_catalog_launch(const core::agent_profile& aProfile, std::string aProgram, std::vector<std::string> aFixed, const environment_reader& aParent)
		-> agent_launch_request;
	/// \brief The catalog run's models: each listed model not hidden, its
	/// name, display name, efforts and default, bounded; none when the run
	/// did not answer.
	[[nodiscard]] auto decode_agent_model_catalog(const agent_run_result& aResult) -> std::vector<agent_model_option>;
	/// \brief RFC-BPR-0131 ([[BPR-2426]]). Antigravity CLI's Check and
	/// catalog probe of `aProgram`, after `aFixed`: `acp`, then `initialize`,
	/// `session/new` and, when advertised, `session/close`. No prompt, no
	/// workspace and no context: an empty folder of its own, the profile's
	/// environment allowlist.
	[[nodiscard]] auto build_antigravity_session_check_launch(const core::agent_profile& aProfile, std::string aProgram, std::vector<std::string> aFixed,
															  const environment_reader& aParent) -> agent_launch_request;
	/// \brief RFC-BPR-0131 ([[BPR-2427]]). The platform this build runs on,
	/// as a recorded qualification names it.
	[[nodiscard]] auto current_agent_host_platform() noexcept -> core::agent_host_platform;
	/// \brief [[BPR-2427]]. Puts an Antigravity launch under a recorded
	/// qualification: the launcher and the decoder hold it to the record, and
	/// the record's launch arguments follow `acp`. False, and the request
	/// unchanged, for a launch that is not Antigravity's or a record that is
	/// not valid.
	[[nodiscard]] auto apply_antigravity_qualification(agent_launch_request& aRequest, const core::antigravity_qualification& aRecord) -> bool;
	/// \brief RFC-BPR-0131 amendment of 2026-11-29 ([[BPR-2429]]). The same,
	/// for a record that names BetterPullReview's own settings folder: the
	/// folder the host prepared (`prepare_antigravity_settings_folder`) is
	/// named first (`core::antigravity_launch_arguments`). False, and the
	/// request unchanged, when the record names a folder and `aSettingsFolder`
	/// is not a valid one.
	[[nodiscard]] auto apply_antigravity_qualification(agent_launch_request& aRequest, const core::antigravity_qualification& aRecord, std::string_view aSettingsFolder) -> bool;
	/// \brief [[BPR-2426]]. What an Antigravity session check's session
	/// offered: each value of its model option, by value and name, the
	/// current one the default, carrying the levels its thinking-level option
	/// offers (for the current model only: the levels of another are known
	/// once it is chosen), and those levels as the catalog's own. A model or
	/// level `valid_claude_model` or `valid_agent_effort` would not take is
	/// left out. None when the run did not succeed or reported no options.
	[[nodiscard]] auto decode_antigravity_session_catalog(const agent_run_result& aResult) -> agent_harness_catalog;
	/// \brief Claude Code's `--help` run of `aProgram`, after `aFixed`.
	[[nodiscard]] auto build_agent_help_launch(const core::agent_profile& aProfile, std::string aProgram, std::vector<std::string> aFixed, const environment_reader& aParent)
		-> agent_launch_request;
	/// \brief The effort levels `--help` lists for `--effort`, in its order:
	/// `--effort <level> ... (low, medium, high, xhigh, max)`; none when it
	/// lists none.
	[[nodiscard]] auto decode_agent_help_efforts(const agent_run_result& aResult) -> std::vector<std::string>;
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_LAUNCH_HPP
