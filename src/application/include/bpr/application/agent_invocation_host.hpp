#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_INVOCATION_HOST_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_INVOCATION_HOST_HPP

#include "bpr/application/agent_finding_delivery.hpp"
#include "bpr/application/agent_host_policy_source.hpp"
#include "bpr/application/agent_launch.hpp"
#include "bpr/application/agent_session_edit.hpp"
#include "bpr/application/agent_workspace.hpp"
#include "bpr/application/agent_workspace_expiry.hpp"
#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/application/insights_observer.hpp"
#include "bpr/application/native_agent_session.hpp"
#include "bpr/application/port.hpp"
#include "bpr/application/private_review_application_host.hpp"
#include "bpr/core/agent_profile.hpp"

#include <atomic>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace bpr::application {
	struct agent_invocation_request
	{
		core::application_session_id        ApplicationSession;
		core::pull_request_authority        Authority;
		core::agent_profile_id              Profile;
		agent_context_observation           Context;
		bool                                ExistingCheckoutChosen = false;
		std::optional<checkout_observation> ExistingCheckout;
		/// The frozen per-path alignment facts a returned finding is checked
		/// against: the comparison each path was aligned under, its line counts
		/// on both sides, and the segment, group, and move identities that
		/// alignment contained.
		///
		/// Stated here, as values, rather than read from a live alignment when
		/// a result arrives. That is the whole point: an alignment consulted at
		/// delivery is whichever one exists then, and measuring an older
		/// answer against it is the silent re-anchoring RFC-BPR-0012 forbids.
		/// The host pairs these with the admitted session's own binding to make
		/// the `core::agent_finding_snapshot` it validates against; the binding
		/// is deliberately not caller-supplied, so a caller cannot name a
		/// revision the session was not started against.
		///
		/// An empty list is a complete answer, not a missing one: every finding
		/// then arrives unanchored, which is what a caller that froze nothing
		/// has evidence for.
		std::vector<core::agent_finding_snapshot_file> FrozenFiles;
		/// The already-admitted session this turn continues, when it continues
		/// one instead of starting one.
		///
		/// \details RFC-BPR-0012's `continue_against_old_revision`. A reviewer
		/// who chooses it is asking about the revision their session was bound
		/// to, which is no longer the revision under review, so the host may
		/// not answer under a session bound to the head that moved.
		///
		/// Engaged, this turn runs under exactly this session: no identity is
		/// allocated, and the frozen snapshot's `Binding` is read out of this
		/// value. That keeps the property the empty case has for a different
		/// reason — **the snapshot's binding is the session's binding, always**
		/// — while letting the session be an older one. What a caller may not
		/// do is disagree with itself: `Context.Binding` must equal this
		/// session's own `Binding`, and a turn whose two revisions differ is
		/// refused as `agent_continuation_binding_mismatch` rather than run
		/// under either of them.
		///
		/// Absent is the ordinary case and the only one that reaches the
		/// catalog: the turn is about the revision under review, the host
		/// admits a new identity, and a caller-named revision is refused as
		/// `stale_or_mismatched_agent_context` exactly as before.
		std::optional<core::agent_session> ContinuedSession;
		bool                               WritingOnly = false;
		core::agent_setting_facts          RequestedSettings;
		std::optional<private_run_intent>  PrivateRun;
		/// [[BPR-1751]], RFC-BPR-0092 Q7. The reviewer's linked clone,
		/// whose history the session's workspace borrows read-only.
		std::optional<std::filesystem::path> HistoryClone;
		/// [[BPR-1884]]. `HistoryClone` is the clone BetterPullReview keeps,
		/// which the host may bring up to the pull request before it lends.
		bool HistoryCloneManaged = false;
		/// [[BPR-1753]], owner decision 2026-10-23 ("I guess we can keep
		/// a timeout as an option, but i wouldnt want it on by default for my
		/// work"): the run's time limit when the reviewer set one; none runs
		/// until the agent finishes or Stop.
		std::optional<int> RunLimitMilliseconds;
		/// [[BPR-1900]]. A tour drafting run: the workspace, read-only tools.
		/// Admitted for qualified Claude/Codex protocols, including native continuation.
		/// Never with `WritingOnly`, the existing checkout or a private run.
		bool ReadOnlyTools = false;
		/// [[BPR-1918]]. A custom profile that opted out of strict run
		/// checks; the host passes it to the launch as it is.
		agent_run_checks RunChecks = agent_run_checks::strict;
		/// [[BPR-1900]]. Paths, relative to the workspace, whose lines the
		/// host counts once the workspace is made and before the agent starts
		/// (`agent_run_result::MeasuredLines`), so the core can check a
		/// proposed stop's lines. At most `maximum_measured_paths`; a link, a
		/// folder or a file over `maximum_measured_bytes` is not counted.
		std::vector<std::string> MeasurePaths;
		/// Host-minted entry incarnation; absent preserves non-conversational callers.
		std::string NativeAgentIdentity;
		/// Surface/thread scope; Agent tab and tour scopes never share a handle.
		std::string NativeScope;
		bool        NativeStartAtCurrentRevision = false;
		std::string NativeQuestion;
		std::string SelectedConversation;
		bool        TranscriptReplay = false;
		/// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24. How
		/// the reviewer chose to carry work that stopped the conversation's
		/// workspace from moving to the head under review; `none` on a plain
		/// send. With `ask_agent`, `ReconcilePrompt` is the built-in prompt the
		/// turn asks after the move note (`default_reconcile_prompt`).
		core::conversation_reconcile Reconcile = core::conversation_reconcile::none;
		std::string                  ReconcilePrompt;
		/// [[BPR-2007]], RFC-BPR-0104. The turn gets its session's scratch
		/// folder and the narrow allowance to write and run there. Only an
		/// Agent tab turn: never with `WritingOnly` or `ReadOnlyTools`.
		bool ScratchFolder = false;
		/// [[BPR-2008]]. The reviewer allowed building and testing in this
		/// pull request; granted only in a disposable checkout.
		bool BuildsAndTests = false;
		/// [[BPR-2307]]. The custom Codex agent relies on its launcher's
		/// sandbox (`agent_launch_options::RelyOnLauncherSandbox`).
		bool RelyOnLauncherSandbox = false;
		/// RFC-BPR-0134 ([[BPR-2485]], AC09). Try this fix: this turn only,
		/// the added agent's profile with one remedy's edit
		/// (`agent_launch_options::TriedLaunch`).
		std::optional<core::launch_profile> TriedLaunch;
		/// RFC-BPR-0104 as amended 2026-11-11. The scratch folder's limit as
		/// set; a turn that passes it is stopped.
		std::uint32_t ScratchLimitMiB = core::default_agent_scratch_limit_mib;
		/// [[BPR-2138]], [[BPR-2139]], [[BPR-2140]] (owner, 2026-11-12). The
		/// launch path, the agent's MCP servers setting, and a built-in
		/// prompt's instructions with where they go (`agent_launch_options`).
		core::agent_run_path    Path       = core::agent_run_path::agent_tab;
		core::agent_mcp_servers McpServers = core::agent_mcp_servers::off;
		core::agent_web_search  WebSearch  = core::agent_web_search::off;
		/// RFC-BPR-0143 ([[BPR-2565]]). The agent's Check tools setting, as
		/// held; the host gives the launch only what
		/// `core::check_tools_for` decides from it (a check question's first
		/// answer), and nothing on any other run.
		std::vector<std::string> CheckTools;
		/// RFC-BPR-0143 AC09 ([[BPR-2604]]). This Agent tab turn belongs to
		/// the conversation Ask more on a check answer opened or continued
		/// (`core::decide_check_tools_turn`): its launch carries `CheckTools`.
		bool ContinuesCheckAnswer = false;
		/// RFC-BPR-0141 ([[BPR-2562]]). Started by babysitting, not by a press:
		/// Insights records it so, and it never holds up a preparation run.
		bool                             Prepared = false;
		std::string                      SystemInstructions;
		core::agent_instruction_delivery Instructions = core::agent_instruction_delivery::system_prompt;
		/// [[BPR-2463]]. The agent's Skills setting; native unless the
		/// reviewer chose the deprecated copy for it.
		core::skill_delivery SkillDelivery = core::skill_delivery::native;
		/// [[BPR-2264]]. The Writing style Feature the launch appends
		/// (`agent_launch_options::WritingStyle`); empty: none.
		std::string WritingStyle;

		auto operator<=>(const agent_invocation_request&) const = default;
	};

	/// \brief What "no limit" is to the process launchers: the longest wait
	/// an `int` of milliseconds can name, a little under 25 days. A run that
	/// long is ended only by Stop, closing the window or quitting.
	inline constexpr int agent_run_without_limit = std::numeric_limits<int>::max();
	/// \brief [[BPR-1900]]. The bounds on `agent_invocation_request::MeasurePaths`.
	inline constexpr std::size_t maximum_measured_paths = 512U;
	inline constexpr std::size_t maximum_measured_bytes = 8U * 1024U * 1024U;
	/// \brief [[BPR-1900]]. Counts the lines of each of `aPaths` under
	/// `aRoot`: a regular file reached without following a link, inside the
	/// root, at most `maximum_measured_bytes`. A path it cannot count is left
	/// out. A last line without a newline counts.
	[[nodiscard]] auto measure_workspace_lines(const std::filesystem::path& aRoot, const std::vector<std::string>& aPaths) -> std::vector<std::pair<std::string, std::uint32_t>>;

	/// \brief Exact identity admitted for one invocation's UI projections.
	struct agent_invocation_projection_identity
	{
		core::application_session_id ApplicationSession;
		core::pull_request_authority Authority;
		core::agent_session          Session;
		std::uint64_t                InvocationGeneration = 0U;

		auto operator<=>(const agent_invocation_projection_identity&) const
			= default;
	};

	/// \brief Non-sensitive latest-session presentation for the current review.
	struct agent_session_catalog_projection
	{
		std::optional<core::agent_session>        Latest;
		std::optional<core::agent_session_status> LatestStatus;
		std::optional<core::agent_session_id>     Next;

		auto operator<=>(const agent_session_catalog_projection&) const = default;
	};

	/// \brief The key a pull request's shared (retained) workspace is kept
	/// under: its authority and the base and head it was made at. The setup's
	/// workspace check is kept under it too ([[BPR-2261]]).
	[[nodiscard]] auto agent_workspace_key(const core::pull_request_authority& aAuthority, const core::agent_revision_binding& aBinding) -> std::string;

	class agent_invocation_projection_port
	{
	public:
		virtual ~agent_invocation_projection_port() = default;

		virtual void offer(std::span<const core::agent_profile> aProfiles) = 0;
		virtual void refuse(std::string_view aReason)                      = 0;
		virtual void admit(
			const agent_invocation_projection_identity& aIdentity) = 0;
		virtual void start(
			const agent_invocation_projection_identity& aIdentity,
			const prepared_workspace&                   aWorkspace) = 0;
		virtual void stream(
			const agent_invocation_projection_identity& aIdentity,
			const agent_stream_event&                   aEvent) = 0;
		virtual void finish(
			const agent_invocation_projection_identity& aIdentity,
			const agent_run_result&                     aResult) = 0;
		/// \brief Reports one run's validated findings on the completion lane.
		///
		/// \details Called at most once per run, immediately before `finish`,
		/// and only when the turn returned a payload. The delivery carries the
		/// session's own binding and one core verdict per finding; a
		/// presentation reads verdicts rather than deciding them.
		///
		/// Deliberately not pure. Presenting findings is RFC-BPR-0012's widget
		/// slice, and making every existing implementor answer a question it
		/// has no queue for would be a change to presentation dressed as a
		/// change to the host. The default presents nothing and refuses
		/// nothing.
		virtual void deliver_findings(
			const agent_invocation_projection_identity& aIdentity,
			const agent_finding_delivery&               aDelivery)
		{
			static_cast<void>(aIdentity);
			static_cast<void>(aDelivery);
		}
		virtual void private_changed(const agent_invocation_projection_identity&, const private_review_delta&) { }
		virtual void private_refused(const agent_invocation_projection_identity&, const private_run_error&) { }
		/// \brief Restores a durable native binding without an invocation or opaque handle.
		virtual void restore_native_session(const core::agent_session&) { }
		/// \brief Owner, 2026-11-24. The selected native conversation of
		/// `aProfile` is pinned to `aBinding`, another revision than the one
		/// under review, and has no runtime session to restore (a replay, or a
		/// turn that ended before the agent named its session). The chat is
		/// told, so it offers the revision choice before a question is sent.
		virtual void pin_native_conversation(core::agent_profile_id aProfile, const core::agent_revision_binding& aBinding)
		{
			static_cast<void>(aProfile);
			static_cast<void>(aBinding);
		}
		virtual void present_native_history(const native_agent_history_projection&) { }
		virtual void present_session_catalog(
			const agent_session_catalog_projection& aProjection) = 0;
	};

	struct agent_invocation_host_statistics
	{
		std::uint64_t CoreDecisions            = 0U;
		std::uint64_t WorkspaceStarts          = 0U;
		std::uint64_t ProcessStarts            = 0U;
		std::uint64_t WorkspaceCleanups        = 0U;
		std::uint64_t WorkspaceCleanupFailures = 0U;
		/// [[BPR-2534]]. Workspaces whose removal failed after their turn
		/// ended, set aside for a later retry rather than holding the host.
		std::uint64_t WorkspacesSetAside       = 0U;
		std::uint64_t SessionAdmissions        = 0U;
		std::uint64_t SessionAdmissionFailures = 0U;

		auto operator<=>(const agent_invocation_host_statistics&) const = default;
	};

	/// \brief Composes core legality, exact context, workspace and child effects.
	class agent_invocation_host final
	{
	public:
		agent_invocation_host(
			std::vector<core::agent_profile>     aProfiles,
			std::vector<core::agent_host_policy> aPolicies,
			std::filesystem::path                aWorkspaceParent,
			agent_session_catalog_port&          aSessions,
			agent_workspace_port&                aWorkspaces,
			agent_process_port&                  aProcesses,
			environment_reader                   aEnvironment,
			effect_executor&                     aEffects,
			decision_executor&                   aDecisionLane,
			agent_invocation_projection_port&    aProjection,
			private_agent_run_port* aPrivateRuns = nullptr, native_agent_session_store_port* aNativeSessions = nullptr, diagnostic_log_port* aLog = nullptr);
		/// \brief [[BPR-2257]]. Decides each host by the policy \p aPolicies
		/// holds when it is asked, so a host allocated after composition is
		/// decided by its own policy. A null source maps no host.
		agent_invocation_host(
			std::vector<core::agent_profile>                aProfiles,
			std::shared_ptr<const agent_host_policy_source> aPolicies,
			std::filesystem::path                           aWorkspaceParent,
			agent_session_catalog_port&                     aSessions,
			agent_workspace_port&                           aWorkspaces,
			agent_process_port&                             aProcesses,
			environment_reader                              aEnvironment,
			effect_executor&                                aEffects,
			decision_executor&                              aDecisionLane,
			agent_invocation_projection_port&               aProjection,
			private_agent_run_port* aPrivateRuns = nullptr, native_agent_session_store_port* aNativeSessions = nullptr, diagnostic_log_port* aLog = nullptr);
		~agent_invocation_host();

		agent_invocation_host(const agent_invocation_host&) = delete;
		auto operator=(const agent_invocation_host&)
			-> agent_invocation_host& = delete;

		void observe(
			core::application_session_id aApplicationSession,
			core::pull_request_authority aAuthority,
			core::agent_revision_binding aBinding);
		/// \brief Loads only the selected native binding; viewing never starts a process.
		void restore_native(core::agent_profile_id aProfile, std::string aAgentIdentity, std::string aScope, std::optional<std::string> aChoice = std::nullopt);
		/// \brief [[BPR-2181]]. Another host (the session's profile-owned
		/// runtime) recorded a turn in the native store this host restores
		/// from: the next `restore_native` reads the store again rather than
		/// keeping the history it last presented. Call on the decision lane.
		void native_history_changed();
		/// \brief [[BPR-2377]]. Answered once on the decision lane.
		using session_edit_answer = std::function<void(const agent_session_edit_receipt&)>;
		/// \brief [[BPR-2377]]. Names the session \p aId of \p aScope ("agent-tab",
		/// or a tour thread's) on this pull request with \p aName, tidied by
		/// core; empty restores its default title. Allowed while a turn runs.
		void rename_native_session(core::agent_profile_id aProfile, std::string aAgentIdentity, std::string aScope, std::string aId, std::string aName, session_edit_answer aAnswer);
		/// \brief [[BPR-2377]]. Deletes the session \p aId of \p aScope on this
		/// pull request: refused (`running`) while this host has a turn or an
		/// admission in flight, or any turn holds a lease of its workspace or
		/// of this pull request's workspace; removes its retained workspace
		/// when no other session uses it (refused, changing nothing, when that
		/// removal fails); then forgets its record and transcript. The agent's
		/// own native session files are never touched. On success the history
		/// is shown again.
		void delete_native_session(core::agent_profile_id aProfile, std::string aAgentIdentity, std::string aScope, std::string aId, session_edit_answer aAnswer);
		/// \brief [[BPR-2377]]. Delete all sessions…: every session History
		/// lists for this agent in \p aScope, each as `delete_native_session`
		/// would; one running or whose workspace could not be removed safely
		/// is kept and counted in the receipt.
		void delete_all_native_sessions(core::agent_profile_id aProfile, std::string aAgentIdentity, std::string aScope, session_edit_answer aAnswer);
		/// \brief [[BPR-2377]]. What removes a deleted session's own retained
		/// workspace. Set once at composition; without one such a deletion is
		/// refused and the session kept.
		void set_retained_workspace_files(retained_workspace_files_port* aFiles);
		/// \brief RFC-BPR-0121 ([[BPR-2084]]). Counts each admitted turn's
		/// start and end, by its Insights row, with the cost its agent
		/// reported. None counts nothing.
		void set_insights_observer(std::shared_ptr<insights_observer> aObserver);
		/// \brief [[BPR-2257]]. Decides the offered profiles again, for a
		/// policy source that changed while a review is observed.
		void refresh_offerings();
		void clear();
		void dispatch(agent_invocation_request aRequest);
		void cancel();
		/// \brief [[BPR-2153]], RFC-BPR-0126 Q14/Q17. Whether the run `aRun`
		/// (the identity the projection was given at `admit`/`start`) could
		/// take a correction now, from local observations only: it must be the
		/// run now active, on a kept native connection of a driver with a
		/// steering channel, whose runtime has reported a qualified version
		/// (`version_unknown` until Claude's init says it). Never a probe.
		[[nodiscard]] auto steer_support(const agent_invocation_projection_identity& aRun) const -> core::agent_steer_support;
		/// \brief Answered once on the decision lane.
		using steer_answer = std::function<void(const agent_steer_receipt&)>;
		/// \brief [[BPR-2153]]. Hands the reviewer's correction to the run
		/// `aRun`, after its current tool call.
		///
		/// \details Keeps the run's conversation, workspace, model, effort,
		/// permissions, deadline and limits (Q15, Q18): only the text goes.
		/// Never starts a turn, a process or a probe. A correction that cannot
		/// be handed off is answered `unsent` with why (`other_run` when `aRun`
		/// is not the active run, `empty_text` or `text_too_long` for its
		/// text), and a refused one `refused`, so the caller can queue it.
		void steer(const agent_invocation_projection_identity& aRun, std::string aText, steer_answer aAnswer);
		void shutdown();
		void retry_cleanup();
		/// \brief [[BPR-2007]]. Where scratch folders are made, one per native
		/// session (kept with it) or per turn (removed when it ends). Set once
		/// at composition, before any dispatch; empty grants none.
		void set_scratch_root(std::filesystem::path aRoot);
		/// \brief RFC-BPR-0131 ([[BPR-2427]]). The recorded qualifications an
		/// Antigravity review runs under, read for \p aPlatform. Set once at
		/// composition, before any dispatch. Until it is set: the shipped
		/// table (`core::shipped_antigravity_qualifications`, empty until
		/// BPR-2429) and this build's platform, so no Antigravity review runs.
		void set_antigravity_qualifications(std::vector<core::antigravity_qualification> aQualified, core::agent_host_platform aPlatform);
		/// \brief RFC-BPR-0131 amendment of 2026-11-29 ([[BPR-2429]]). The
		/// same, with BetterPullReview's own Antigravity settings folder for a
		/// record that names one: prepared before each such launch
		/// (`prepare_antigravity_settings_folder`). With none, or one that
		/// cannot be prepared, such a record starts nothing.
		void set_antigravity_qualifications(std::vector<core::antigravity_qualification> aQualified, core::agent_host_platform aPlatform, std::filesystem::path aSettingsFolder);

		/// \brief [[BPR-1751]], RFC-BPR-0092 Check it works. Makes the
		/// workspace an Ask on this binding would make, through the same
		/// workspace port, then removes it, and answers on the decision lane.
		/// [[BPR-2261]]. When the pull request's retained workspace is kept
		/// for this binding, it is checked as a reattaching turn checks it
		/// instead, and nothing is made or removed; one a turn holds now
		/// passes as it is.
		/// [[BPR-2345]]. With none kept, the workspace it makes is the one a
		/// turn would make (retained, from the same clone), and it is kept as
		/// the pull request's retained workspace (`keep_workspace`) instead of
		/// removed, so the first turn reattaches it rather than making it
		/// again. Only when it cannot be kept is it removed.
		/// \details No session is admitted and no agent runs: the probe's
		/// session identity is from a reserved range no durable session uses.
		/// It counts toward quiescence until it answers.
		using workspace_probe_answer = std::function<void(std::expected<prepared_workspace, agent_workspace_error>)>;
		void probe_workspace(core::application_session_id aApplicationSession, core::pull_request_authority aAuthority, core::agent_revision_binding aBinding,
							 std::optional<std::filesystem::path> aHistoryClone, bool aHistoryCloneManaged, workspace_probe_answer aAnswer, std::stop_token aStop = { });

		[[nodiscard]] auto is_quiescent() const noexcept -> bool;
		/// \brief [[BPR-2181]]. Called on the decision lane when the host is
		/// quiescent again after a run retired (its workspace cleaned up and
		/// its helpers settled): the retirement event a queue releases its
		/// next message on. Set on the decision lane.
		void               set_retired_observer(std::function<void()> aObserver);
		[[nodiscard]] auto statistics() const noexcept
			-> agent_invocation_host_statistics;

	private:
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_INVOCATION_HOST_HPP
