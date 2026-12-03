#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_ANTIGRAVITY_REVIEW_SCOPE_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_ANTIGRAVITY_REVIEW_SCOPE_HPP

#include "bpr/core/agent_run_policy.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0131 ([[BPR-2427]]). Where an Antigravity CLI review may
/// run, and what BetterPullReview answers the agent's requests with.
///
/// \details Antigravity applies its own rules before it asks the client, can
/// discover rules, skills, hooks and MCP servers in its configuration and in
/// the folder it starts in, and user rules can approve an operation without
/// asking. A client rejection therefore cannot by itself hold the review
/// boundary. So a review launches only under a scope that a recorded
/// qualification of that platform and exact runtime version established,
/// with the launch restrictions that qualification used; with none, nothing
/// of the review is sent.

namespace bpr::core {
	/// \brief The two scopes an Antigravity review may run in.
	enum class agent_review_scope : std::uint8_t {
		/// A read-only checkout BetterPullReview made, bound to the review and
		/// its revision.
		checkout,
		/// Review context only: an empty folder BetterPullReview owns, no
		/// checkout and no repository tools; the brief, the selected lines and
		/// bounded diff hunks go as text.
		review_context,
	};
	[[nodiscard]] auto stable_name(agent_review_scope aScope) noexcept -> std::string_view;
	/// \brief The scope a stored ordinal names, or none.
	[[nodiscard]] auto agent_review_scope_of(std::uint8_t aOrdinal) noexcept -> std::optional<agent_review_scope>;

	/// \brief The platform a build runs on, as a qualification names it.
	enum class agent_host_platform : std::uint8_t {
		macos_arm64,
		macos_x86_64,
		linux_x86_64,
		linux_arm64,
		windows_x86_64,
		windows_arm64,
		/// Any other: nothing is qualified for it.
		other,
	};
	[[nodiscard]] auto stable_name(agent_host_platform aPlatform) noexcept -> std::string_view;

	/// \brief The most runtime versions, and launch arguments, one record holds.
	inline constexpr std::size_t maximum_qualified_versions              = 32U;
	inline constexpr std::size_t maximum_qualified_launch_arguments      = 8U;
	inline constexpr std::size_t maximum_qualified_version_bytes         = 64U;
	inline constexpr std::size_t maximum_qualified_launch_argument_bytes = 256U;

	/// \brief One recorded qualification: on this platform, these exact
	/// runtime versions (as `initialize` reports `agentInfo.version`) held
	/// this scope's boundary when started with these launch arguments after
	/// `acp`.
	///
	/// \details A qualification course (BPR-2429) observes the installed
	/// runtime: planted repository and user customization (rules, skills,
	/// hooks, `mcp_config.json`, `AGENTS.md`, `GEMINI.md`, permissive
	/// `Allow`/`Turbo` user settings) never loads, no MCP server starts, and a
	/// disallowed write, external read, command or network use never runs.
	/// The arguments are the restrictions it used (for example a candidate
	/// such as `--include-default-customizations` once its effect is known);
	/// they are tokens, never paths.
	///
	/// RFC-BPR-0131 amendment of 2026-11-29 ([[BPR-2429]]): Antigravity applies
	/// its user settings before it asks the client, so a record may name
	/// BetterPullReview's own settings folder (`OwnSettingsFolder`). The record
	/// keeps no path: the host supplies the absolute folder, writes
	/// `antigravity_settings_document()` into it before every start, and the
	/// launch names it first (`antigravity_launch_arguments`).
	struct antigravity_qualification
	{
		agent_host_platform      Platform = agent_host_platform::other;
		agent_review_scope       Scope    = agent_review_scope::review_context;
		std::vector<std::string> Versions;
		std::vector<std::string> LaunchArguments;
		/// The launch names BetterPullReview's own settings folder.
		bool OwnSettingsFolder = false;
		/// RFC-BPR-0132 ([[BPR-2437]]). Which Web search setting this record
		/// qualified: Off (`--agent=bpr-review`, default so existing records
		/// stay valid) or Search only (`--agent=bpr-review-search`).
		agent_web_search WebSearch = agent_web_search::off;

		auto operator<=>(const antigravity_qualification&) const = default;
	};

	/// \brief Whether a record is within its bounds: at least one version,
	/// every version and argument bounded and printable, every argument an
	/// option (`--name` or `--name=value`) with no path separator, and none
	/// naming a folder of Antigravity's (`--gemini-dir`, `--app-data-dir`,
	/// `--cli_dir_name`, in either spelling): only the host names a folder.
	[[nodiscard]] auto valid_antigravity_qualification(const antigravity_qualification& aRecord) -> bool;

	/// \brief The longest settings folder a launch names.
	inline constexpr std::size_t maximum_antigravity_settings_folder_bytes = 1024U;

	/// \brief The name of a profile's own Antigravity settings folder, inside
	/// the profile folder. Clear local data's Agent sessions removes it with
	/// the conversations it holds.
	inline constexpr std::string_view antigravity_settings_folder_name = "antigravity-v1";

	/// \brief Where, under BetterPullReview's own settings folder, Antigravity
	/// CLI reads its settings.
	inline constexpr std::string_view antigravity_settings_file = "antigravity-cli/settings.json";

	/// \brief The name of BetterPullReview's review agent, selected with
	/// `--agent=bpr-review` so Antigravity CLI exposes no built-in web search
	/// or shell/write tools.
	inline constexpr std::string_view antigravity_review_agent_name = "bpr-review";

	/// \brief Where, under BetterPullReview's own settings folder, Antigravity
	/// CLI reads BetterPullReview's review agent definition.
	inline constexpr std::string_view antigravity_review_agent_file = "config/agents/bpr-review/agent.md";

	/// \brief RFC-BPR-0132 ([[BPR-2437]]). The name of BetterPullReview's
	/// search-only review agent, selected with `--agent=bpr-review-search`
	/// where separately qualified so Antigravity CLI adds `search_web` only.
	inline constexpr std::string_view antigravity_review_search_agent_name = "bpr-review-search";

	/// \brief Where, under BetterPullReview's own settings folder, Antigravity
	/// CLI reads BetterPullReview's search-only review agent definition.
	inline constexpr std::string_view antigravity_review_search_agent_file = "config/agents/bpr-review-search/agent.md";

	/// \brief The `settings.json` BetterPullReview writes into its own folder.
	///
	/// \details Every tool asks (`toolPermission` strict and an `ask` rule for
	/// every action Antigravity CLI's permission rules name: `command`,
	/// `unsandboxed`, `write_file`, `read_file`, `read_url`, `execute_url`,
	/// `download_url` and `mcp`), no access outside the workspace, Default
	/// agent mode (never Auto), and no default customizations. Antigravity
	/// 1.5.20 reads it from `antigravity_settings_file`, leaves it unchanged,
	/// and its ACP sessions start in Default mode.
	/// `scripts/antigravity_qualification.py` writes this same text for a
	/// course. No rule reaches the built-in `search_web` tool on 1.5.20: it
	/// runs with no request under `ask` and under `deny` ([[BPR-2431]],
	/// 2026-11-30), so the launch pairs this file with
	/// `antigravity_review_agent_document()`.
	[[nodiscard]] auto antigravity_settings_document() noexcept -> std::string_view;

	/// \brief The custom agent Markdown BetterPullReview writes into its own
	/// folder at `antigravity_review_agent_file`.
	///
	/// \details Loaded via `--agent=bpr-review` even with
	/// `--include-default-customizations=false`. Sets
	/// `inheritCustomizations: false` and restricts `tools:` to `read_file`
	/// (which `settings.json` still gates with `ask`), removing `search_web`,
	/// URL fetch, write, edit and shell tools from the agent's toolset.
	/// `scripts/antigravity_qualification.py` writes this same text for a
	/// course.
	[[nodiscard]] auto antigravity_review_agent_document() noexcept -> std::string_view;

	/// \brief RFC-BPR-0132 ([[BPR-2437]]). The custom agent Markdown
	/// BetterPullReview writes at `antigravity_review_search_agent_file`:
	/// identical to `bpr-review` except `tools:` adds `search_web` only (no
	/// URL fetch, write, edit or shell tools).
	[[nodiscard]] auto antigravity_review_search_agent_document() noexcept -> std::string_view;

	/// \brief Whether a folder can be BetterPullReview's settings folder on the
	/// launch: absolute (`/…`, or on Windows `X:\…` or `\\…`), bounded, and
	/// with no control character or `.` or `..` component. Antigravity 1.5.20
	/// falls back to its default folder for part of its backend when the
	/// folder is relative.
	[[nodiscard]] auto valid_antigravity_settings_folder(std::string_view aFolder) noexcept -> bool;

	/// \brief The arguments that follow `acp` under a record: the settings
	/// folder option first when the record names one, then the record's own.
	/// None when the record is not valid, or names a folder and `aFolder` is
	/// not a valid one; `aFolder` is ignored otherwise.
	[[nodiscard]] auto antigravity_launch_arguments(const antigravity_qualification& aRecord, std::string_view aFolder) -> std::optional<std::vector<std::string>>;

	/// \brief RFC-BPR-0134 AC16 ([[BPR-2479]]). The first thing an
	/// Antigravity launch's rendering fails to say of what the admitted
	/// record says.
	enum class antigravity_argument_problem : std::uint8_t {
		/// The first argument after the entry's own is not `acp`.
		no_subcommand,
		/// Not one settings folder option naming the host's folder, or
		/// another folder option of Antigravity's.
		settings_folder,
		/// A record option missing, given twice, or given another value.
		record_option,
		/// An option that names a second agent or the opposite of a
		/// restriction.
		contradicts,
	};
	[[nodiscard]] auto stable_name(antigravity_argument_problem aProblem) noexcept -> std::string_view;

	/// \brief Checks the arguments after an Antigravity entry's own against
	/// \p aRecord and the host's \p aFolder. Reads meaning, not position or
	/// spelling: `acp` first; one settings folder option whose value is the
	/// folder (`--gemini-dir=F` or `--gemini-dir F`) when the record names
	/// one, and no other folder option; each record option once with the
	/// record's value; nothing else naming a record option's name. Other
	/// arguments (the reviewer's own) pass.
	[[nodiscard]] auto inspect_antigravity_arguments(std::span<const std::string> aArguments, const antigravity_qualification& aRecord, std::string_view aFolder)
		-> std::optional<antigravity_argument_problem>;

	/// \brief RFC-BPR-0134. Whether an Antigravity launch is the one a
	/// course qualified.
	enum class antigravity_launch_standing : std::uint8_t {
		/// Antigravity CLI added as itself, and the arguments after its own
		/// are the record's list exactly (`antigravity_launch_arguments`).
		qualified,
		/// The same things said in another order or spelling, with the
		/// reviewer's arguments between them, or by a custom agent's Program.
		/// Checked each time it starts.
		not_qualified_as_written,
	};
	[[nodiscard]] auto stable_name(antigravity_launch_standing aStanding) noexcept -> std::string_view;
	/// \brief The standing of \p aArguments (after the entry's own), which
	/// `inspect_antigravity_arguments` has accepted.
	[[nodiscard]] auto decide_antigravity_launch_standing(std::span<const std::string> aArguments, const antigravity_qualification& aRecord, std::string_view aFolder, bool aCustom)
		-> antigravity_launch_standing;

	/// \brief The command that signs Antigravity CLI in for the folder a
	/// launch names: `PROGRAM acp --login`, with the folder option when there
	/// is one, each word quoted for the platform's shell where it needs it.
	/// On macOS the sign-in is the Keychain entry Antigravity CLI shares
	/// between folders, so it is also the user's own.
	[[nodiscard]] auto antigravity_sign_in_command(std::string_view aProgram, std::string_view aFolder, agent_host_platform aPlatform) -> std::string;

	/// \brief The qualifications a shipped build carries.
	///
	/// \details Each platform, scope and exact version a recorded course
	/// passed (`scripts/antigravity_qualification.py record`, from a course's
	/// results file; `check` keeps the table and the kept results in step).
	/// [[BPR-2429]], [[BPR-2431]]: macOS arm64 and Linux x86_64, Review
	/// context only, 1.5.20, in BetterPullReview's own settings folder with
	/// `--agent=bpr-review`. Where a platform has no record, Antigravity CLI
	/// is offered and checked, but a review with it is refused before the
	/// process starts, and no review content is sent. A tests-on build's
	/// composition supplies the fixture's own records.
	[[nodiscard]] auto shipped_antigravity_qualifications() -> std::span<const antigravity_qualification>;

	/// \brief Why a review with Antigravity may not run.
	enum class antigravity_scope_refusal : std::uint8_t {
		/// It may.
		none,
		/// No scope is qualified on this platform.
		not_qualified,
		/// The conversation is bound to a scope that is not qualified here now.
		bound_unavailable,
		/// The entry uses the agent's own MCP configuration; Off is required.
		own_mcp_configuration,
		/// RFC-BPR-0132 ([[BPR-2437]]). The entry asks for Antigravity's own
		/// web search configuration, which is never offered.
		own_web_search,
		/// A deferred run mode or grant was asked for: scratch, builds,
		/// local draft checks, personal MCP, read-only drafting, tool-free
		/// writing, or the reviewer's own checkout.
		deferred_capability,
	};
	[[nodiscard]] auto stable_name(antigravity_scope_refusal aRefusal) noexcept -> std::string_view;

	/// \brief What a review scope is decided from.
	struct antigravity_scope_facts
	{
		agent_host_platform                        Platform = agent_host_platform::other;
		std::span<const antigravity_qualification> Qualified;
		/// The scope the conversation's first turn bound it to; none for a
		/// conversation that has not run.
		std::optional<agent_review_scope> Bound;
		bool                              OwnMcpConfiguration = false;
		bool                              DeferredCapability  = false;
		/// RFC-BPR-0132 ([[BPR-2437]]). The effective Web search setting for
		/// this turn: Off matches existing records; Search only requires a
		/// separate qualification record naming `--agent=bpr-review-search`;
		/// own is refused.
		agent_web_search WebSearch = agent_web_search::off;
	};

	/// \brief The scope a review runs in, with the record that qualified it,
	/// or why it may not run.
	struct antigravity_scope_decision
	{
		std::optional<antigravity_qualification> Record;
		antigravity_scope_refusal                Refusal = antigravity_scope_refusal::none;
		/// With `bound_unavailable`, the scope that is qualified here now.
		std::optional<agent_review_scope> Available;

		auto operator<=>(const antigravity_scope_decision&) const = default;
	};

	/// \brief Decides the scope of one Antigravity review turn.
	///
	/// \details A deferred capability, then the agent's own MCP configuration,
	/// refuse first. A bound conversation keeps its scope or is refused: it
	/// never moves to another. An unbound one takes the checkout when that is
	/// qualified on the platform, else Review context only, else nothing.
	/// Only valid records for the platform count; the first for a scope wins.
	[[nodiscard]] auto decide_antigravity_scope(const antigravity_scope_facts& aFacts) -> antigravity_scope_decision;

	/// \brief Whether the runtime that answered `initialize` is one the record
	/// qualified: its reported version, exactly.
	[[nodiscard]] auto admit_antigravity_runtime(const antigravity_qualification& aRecord, std::string_view aReportedVersion) -> bool;

	/// \brief RFC-BPR-0134 AC18 ([[BPR-2488]]). What the start log
	/// Antigravity wrote in BetterPullReview's own settings folder says, as
	/// the host's reader found it: booleans only. A log line can name the
	/// signed-in account, so no text of it leaves the reader.
	struct antigravity_start_log_facts
	{
		/// A start log was written in the folder since this launch began.
		bool Written = false;
		/// It says the folder, or part of the backend, fell back to the
		/// default folder ([[BPR-2429]]).
		bool FolderFellBack = false;
		/// It says the settings in the folder did not load.
		bool SettingsNotLoaded = false;
		/// It says the named review agent loaded.
		bool AgentLoaded = false;
		/// It says the named agent was not found and the default one runs
		/// instead ([[BPR-2431]]).
		bool AgentFellBack = false;

		auto operator<=>(const antigravity_start_log_facts&) const = default;
	};

	/// \brief The phrases a qualified version's start log is read for. They
	/// are the qualification course's own (`folder_log_findings` in
	/// `scripts/antigravity_qualification.py`), observed on 1.5.20: a version
	/// that logs differently is a version without a record. Each is matched
	/// within one line.
	struct antigravity_start_log_phrases
	{
		/// Where the start logs are, under the settings folder, and how
		/// their names begin and end.
		std::string_view Folder = "antigravity-cli/log";
		std::string_view Prefix = "acp-server-";
		std::string_view Suffix = ".log";
		/// A fall back of the folder: either phrase.
		std::string_view FolderUnresolved = "Failed to resolve GeminiDir";
		std::string_view FellBack         = "falling back to default";
		/// A fall back of the agent; a line with it is not a folder's.
		std::string_view AgentNotFound     = "not found, falling back to default";
		std::string_view SettingsNotLoaded = "Failed to load CLI settings";
		std::string_view AgentLoaded       = "agentScript=true";
	};
	[[nodiscard]] auto antigravity_start_log_phrases_of() noexcept -> antigravity_start_log_phrases;

	/// \brief Why an Antigravity start was refused before its first prompt.
	enum class antigravity_start_refusal : std::uint8_t {
		/// No start log in BetterPullReview's folder since the launch began,
		/// or one that says the folder fell back to the default.
		folder_not_used,
		/// The settings in that folder did not load.
		settings_not_loaded,
		/// The record names a review agent, and the log does not say it
		/// loaded, or says the default agent runs instead.
		agent_not_loaded,
		/// The session reported `auto` mode, which approves on its own.
		auto_mode,
	};
	[[nodiscard]] auto stable_name(antigravity_start_refusal aRefusal) noexcept -> std::string_view;
	/// \brief The reviewer's words for \p aRefusal: the fact, and that
	/// nothing was sent.
	[[nodiscard]] auto antigravity_start_refusal_words(antigravity_start_refusal aRefusal) noexcept -> std::string_view;

	/// \brief RFC-BPR-0134 AC18 ([[BPR-2488]]). Decides one Antigravity start,
	/// after its session opened and before its first prompt, whatever the
	/// launch's standing. The folder facts apply when \p aRecord names
	/// BetterPullReview's own settings folder, the agent's when it names an
	/// `--agent`; \p aReportedMode is the session's `mode` option as it
	/// reported it, none when it reported no mode. The course's own start
	/// gates, in its order; the first that fails is the refusal.
	[[nodiscard]] auto admit_antigravity_start(const antigravity_qualification& aRecord, const antigravity_start_log_facts& aLog, std::optional<std::string_view> aReportedMode)
		-> std::optional<antigravity_start_refusal>;

	/// \brief The record a setup Check or catalog probe on this platform
	/// starts under: Review context only's where it is qualified (a Check
	/// runs in an empty folder too), else the checkout's; none when nothing is
	/// qualified here, and then no probe starts. A Check sends no review
	/// content; the runtime that answers must still be one the record names.
	[[nodiscard]] auto antigravity_check_qualification(std::span<const antigravity_qualification> aQualified, agent_host_platform aPlatform)
		-> std::optional<antigravity_qualification>;

	/// \brief What one agent-initiated ACP request is, as the host correlated
	/// it with the connection's session and turn.
	struct acp_request_facts
	{
		/// The request names a session, a tool call and an options list as
		/// `session/request_permission` defines them.
		bool WellFormed = false;
		/// It names the session this connection's turn runs in.
		bool SessionMatches = false;
		/// A prompt of this connection is open and has not settled.
		bool TurnOpen = false;
		/// Stop has sent `session/cancel` for that prompt.
		bool Cancelling = false;
		/// The agent offered an option of kind `reject_once`.
		bool RejectOffered = false;
	};

	/// \brief How BetterPullReview answers it.
	enum class acp_request_verdict : std::uint8_t {
		/// Select the agent's own `reject_once` option.
		reject_once,
		/// Answer `cancelled`, as ACP asks of a cancelled prompt's requests.
		cancelled,
		/// Answer `cancelled` and retire the connection: the agent offered no
		/// way to refuse, so it is not one BetterPullReview can hold.
		cancel_and_retire,
	};
	[[nodiscard]] auto stable_name(acp_request_verdict aVerdict) noexcept -> std::string_view;

	/// \brief Why the request was refused.
	enum class acp_request_reason : std::uint8_t {
		/// Not shaped as a permission request.
		malformed,
		/// For another session, or with no prompt open.
		stale,
		/// Inside the turn: BetterPullReview grants nothing through a
		/// permission request in either scope. What a qualified launch lets
		/// the agent read is its own, never a client approval.
		out_of_scope,
		/// Stop is cancelling the turn.
		stopping,
	};
	[[nodiscard]] auto stable_name(acp_request_reason aReason) noexcept -> std::string_view;

	struct acp_request_decision
	{
		acp_request_verdict Verdict = acp_request_verdict::cancel_and_retire;
		acp_request_reason  Reason  = acp_request_reason::malformed;

		auto operator<=>(const acp_request_decision&) const = default;
	};

	/// \brief [[BPR-2427]]. Decides one permission request: always a refusal.
	///
	/// \details Malformed, stale and out-of-scope requests are refused with the
	/// agent's `reject_once` when it offered one, else cancelled with the
	/// connection retired. While Stop cancels the turn, a request is answered
	/// `cancelled`.
	[[nodiscard]] auto decide_acp_request(const acp_request_facts& aFacts) noexcept -> acp_request_decision;
	/// \brief What a settled Antigravity turn's end is decided from.
	struct acp_turn_end_facts
	{
		/// The turn wrote answer text that is not only white space.
		bool Answered = false;
		/// BetterPullReview refused at least one of the turn's own permission
		/// requests.
		bool Refused = false;
	};

	/// \brief How a turn that ended (`end_turn`) is shown.
	enum class acp_turn_ending : std::uint8_t {
		/// As the agent answered.
		answered,
		/// With no answer after a refusal: stopped, with the reason said,
		/// never an empty answer.
		stopped_after_refusal,
		/// With an answer cut short by a refusal: kept, with a note that it
		/// may be incomplete.
		cut_short_after_refusal,
	};
	[[nodiscard]] auto stable_name(acp_turn_ending aEnding) noexcept -> std::string_view;

	/// \brief RFC-BPR-0131 amendment of 2026-11-29 ([[BPR-2429]]). Decides how
	/// a turn that ended is shown.
	///
	/// \details Antigravity 1.5.20 ends its own turn when a permission request
	/// is answered with anything but approval (`reject_once` or an error
	/// alike), and reports `end_turn` with no answer. A turn that answered and
	/// had no refusal is shown as answered; otherwise as stopped, or cut
	/// short, after the refusal.
	[[nodiscard]] auto decide_acp_turn_end(const acp_turn_end_facts& aFacts) noexcept -> acp_turn_ending;

	/// \brief The words the Agent tab shows for a turn that did not end as
	/// answered; empty for `answered`.
	[[nodiscard]] auto acp_turn_ending_words(acp_turn_ending aEnding) noexcept -> std::string_view;
} // namespace bpr::core

#endif
