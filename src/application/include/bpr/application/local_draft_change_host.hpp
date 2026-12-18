#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_LOCAL_DRAFT_CHANGE_HOST_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_LOCAL_DRAFT_CHANGE_HOST_HPP

#include "bpr/application/author_git_port.hpp"
#include "bpr/application/diff_line_matcher.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/local_presentation.hpp"
#include "bpr/application/port.hpp"
#include "bpr/core/local_draft_change_run.hpp"
#include "bpr/core/local_draft_history.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/// \file
/// \brief RFC-BPR-0115 ([[BPR-2068]]). A local draft's change runs: the
/// Edits this worktree grant and its question, the state recorded before a
/// run, the run itself in the draft's own worktree, the run's changes with
/// Keep and Revert per file, and the report of anything else that moved.
/// \details The author starts each run and nothing else does. The worktree
/// is read and recorded on the effect lane through the author-Git reads and
/// the worktree file port, the agent runs on the agent lane, and Revert
/// writes through the same file port under its rule: only while the file
/// still holds what the run left. Every projection is published on the
/// decision lane. The host never captures a candidate: Keep tells the
/// composition which file the draft's ordinary refresh selects.
namespace bpr::application {
	/// \brief The draft the runs change: its identity, worktree and branch.
	struct local_change_subject
	{
		std::string Draft;
		std::string Worktree;
		std::string SourceBranch;
		std::string Title;
		auto        operator<=>(const local_change_subject&) const = default;
	};

	/// \brief The agent a run goes to, as the window has it chosen.
	struct local_change_agent
	{
		std::string                      Agent;
		std::string                      AgentName;
		std::uint64_t                    Profile  = 0U;
		core::agent_instruction_delivery Delivery = core::agent_instruction_delivery::system_prompt;
		/// Build and run tests is on for this agent in this draft.
		bool Builds = false;
		/// The Changes session's saved handle to resume; empty starts one.
		std::string Handle;
	};

	/// \brief One press: what it is for and its words.
	struct local_change_ask
	{
		core::change_run_kind Kind = core::change_run_kind::ask_for_change;
		std::string           Words;
		/// The Local comment or finding being fixed, verbatim.
		std::string Subject;
		/// The file and lines it is about; empty for the whole change.
		std::string   Path;
		std::uint32_t FirstLine = 0U;
		std::uint32_t LastLine  = 0U;
		/// The Local comment a Fix started from, or zero.
		std::uint64_t Note = 0U;
		/// [[BPR-2602]]. Update from target: the pull request, its target
		/// repository (`host/owner/name`) and branch, the head the branch
		/// must still be at, and Settings → Prompts' guidance.
		std::uint64_t PullRequest = 0U;
		std::string   TargetRepository;
		std::string   TargetRef;
		std::string   ExpectedHead;
		std::string   Guidance;
		/// RFC-BPR-0123 ([[BPR-2109]]). A feedback fix: the answer's form and
		/// the marked quoted data, sent after `Subject` (the question) and kept
		/// on no turn.
		std::string Data;
		/// RFC-BPR-0145 ([[BPR-2572]]). Iterate… on the result: a file the
		/// last run changed that the author edited since, and that is not
		/// among `Chosen`, is named to the run as one to leave, and put back
		/// as the author left it if the run changes it anyway.
		bool                                LeaveHandEdits = false;
		std::vector<std::string>            Chosen;
		std::optional<core::history_target> History;
	};

	/// \brief What the composition knows that decides a start: the draft's
	/// refresh, the editors' unsaved edits, the agent lane, and the worktree.
	using local_change_facts = std::function<core::change_run_facts()>;
	/// \brief [[BPR-2664]]. Reads again what the facts are decided from that
	/// can have gone stale (GitHub's branch), then calls `aThen` on the
	/// decision lane, once, whatever came of the read.
	using local_change_recheck = std::function<void(std::function<void()> aThen)>;

	/// \brief Remembers the Edits this worktree answers, per draft and agent.
	struct local_change_grants
	{
		std::function<bool(const std::string& aDraft, const std::string& aAgent)>              Granted;
		std::function<void(const std::string& aDraft, const std::string& aAgent, bool aAllow)> Remember;
	};

	/// \brief What a run left, for the Changes session's record.
	struct local_change_turn
	{
		std::string                         Agent;
		std::string                         AgentName;
		std::string                         Question;
		std::string                         Answer;
		std::string                         Handle;
		std::optional<std::uint64_t>        CostMicros;
		core::change_run_kind               Kind = core::change_run_kind::ask_for_change;
		std::uint64_t                       Note = 0U;
		std::optional<core::history_result> History;
		core::feedback_observed_files       FeedbackFiles;
		/// [[BPR-2664]]. The run was asked and never started: `Answer` is
		/// BetterPullReview's own reason, not an agent's account, and no item
		/// of it was attempted.
		bool NotStarted = false;
	};

	enum class local_change_stage : std::uint8_t {
		idle,
		/// The grant question is open.
		granting,
		/// Files could not be recorded: the author decides whether to go on.
		confirming,
		recording,
		running,
		observing,
	};
	[[nodiscard]] auto name(local_change_stage aStage) noexcept -> std::string_view;

	struct local_change_projection
	{
		bool                 Active = false;
		local_change_subject Subject;
		local_change_stage   Stage = local_change_stage::idle;
		/// The run asked about or running, and the author's turn.
		std::optional<core::change_run_kind> Kind;
		std::string                          Question;
		/// [[BPR-2663]]. The display name of the agent that run goes to, for
		/// the session that shows its turn; the agent's identity where it
		/// gave no name. It stays the last run's once that ended.
		std::string AgentName;
		/// The grant question, verbatim, while it is open.
		std::string GrantQuestion;
		/// The uncaptured question, while it is open.
		std::string ConfirmQuestion;
		/// The last run's changes, its report and the agent's own account,
		/// which is shown as its claim.
		std::vector<core::run_change>       Changes;
		std::vector<std::string>            Report;
		std::optional<core::git_commit_oid> PreviousHead;
		bool                                Unasked = false;
		std::string                         Answer;
		/// [[BPR-2602]]. The run ended with nothing failed and left a clean
		/// merge on the draft's branch (`core::update_settled`).
		bool Settled = false;
		/// The run's kind once it ended.
		std::optional<core::change_run_kind> Ended;
		/// [[BPR-2664]]. The kind of a run that was asked and did not start;
		/// `Failure` says why, in BetterPullReview's own words. The owner's
		/// run ended this way and nothing on screen said so: the failure was
		/// set, and every surface showed a run only once it ran or ended.
		std::optional<core::change_run_kind> Refused;
		/// Why the last press or run did not go as asked.
		std::string Failure;
		/// The last Revert refused, and why.
		std::string RevertPath;
		std::string RevertRefusal;
		/// RFC-BPR-0145 ([[BPR-2572]]). Files the author edited by hand that
		/// the run was told to leave, sorted.
		std::vector<std::string> Left;
		/// The change shown, as the viewer reads it.
		std::string                               Shown;
		std::shared_ptr<const local_presentation> Presented;
		/// What the running agent is doing.
		std::optional<core::agent_turn_activity> Activity;
		std::uint64_t                            Revision                                                 = 0U;
		auto                                     operator==(const local_change_projection&) const -> bool = default;
	};
	/// \brief A run is with the agent or its worktree is being read: Save,
	/// Commit…, Push and a second change run say why they are unavailable.
	[[nodiscard]] auto running(const local_change_projection& aProjection) noexcept -> bool;

	class local_change_port
	{
	public:
		virtual ~local_change_port()                                     = default;
		virtual void publish(const local_change_projection& aProjection) = 0;
		/// \brief A run ended: its turns for the draft's Changes session.
		virtual void record(const local_change_turn& aTurn) { static_cast<void>(aTurn); }
		/// \brief Keep: the file the draft's refresh selects.
		virtual void keep(const std::string& aPath) { static_cast<void>(aPath); }
		/// \brief Revert wrote the worktree: it is read again.
		virtual void reverted(const std::string& aPath) { static_cast<void>(aPath); }
	};

	class local_draft_change_host final
	{
	public:
		local_draft_change_host(author_git_port& aGit, worktree_file_port& aFiles, std::shared_ptr<diff_line_matcher_port> aMatcher, effect_executor& aEffects,
								decision_executor& aDecisions, local_change_port& aPort, local_change_grants aGrants);
		~local_draft_change_host();
		local_draft_change_host(const local_draft_change_host&)                    = delete;
		auto operator=(const local_draft_change_host&) -> local_draft_change_host& = delete;
		local_draft_change_host(local_draft_change_host&&)                         = delete;
		auto operator=(local_draft_change_host&&) -> local_draft_change_host&      = delete;

		/// \brief Composes the agent runs and what decides a start.
		void set_agent(local_draft_agent_runner aRunner, effect_executor* aLane, local_change_facts aFacts);
		/// \brief [[BPR-2664]]. What a feedback fix reads again before the
		/// worktree is recorded; the start is decided once more after it.
		void set_recheck(local_change_recheck aRecheck);
		/// \brief The draft shown. A different draft drops the last run's
		/// changes. [[BPR-2664]]: a run in flight for the same draft is kept
		/// until it ends, whatever else of the subject changed; only its
		/// title follows at once.
		void open(local_change_subject aSubject);
		void close();
		/// \brief Fix or Ask for a change…: asks the grant once, records the
		/// worktree and runs. Nothing runs when a start is blocked.
		void start(local_change_ask aAsk, local_change_agent aAgent);
		/// \brief The grant question's answer; a yes is remembered, a no starts nothing.
		void answer_grant(bool aAllow);
		/// \brief The uncaptured question's answer.
		void answer_confirm(bool aGo);
		/// \brief Withdraws (or gives) the grant from the grant line.
		void               set_grant(const std::string& aAgent, bool aAllow);
		[[nodiscard]] auto granted(const std::string& aAgent) const -> bool;
		void               keep(std::string aPath);
		void               revert(std::string aPath);
		/// \brief Shows one change's difference in the viewer.
		void show(std::string aPath);
		/// \brief Stop: the run ends and what it left is observed.
		void stop();

		[[nodiscard]] auto projection() const noexcept -> const local_change_projection&;
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;

	private:
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
}

#endif
