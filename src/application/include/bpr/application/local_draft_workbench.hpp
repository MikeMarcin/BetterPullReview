#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_LOCAL_DRAFT_WORKBENCH_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_LOCAL_DRAFT_WORKBENCH_HPP

#include "bpr/application/diff_line_matcher.hpp"
#include "bpr/application/local_check_copies.hpp"
#include "bpr/application/local_draft_discovery.hpp"
#include "bpr/application/local_draft_publishing.hpp"
#include "bpr/application/local_draft_store.hpp"
#include "bpr/application/local_presentation.hpp"
#include "bpr/application/port.hpp"
#include "bpr/application/review_material_bridge.hpp"
#include "bpr/application/review_tour_store.hpp"
#include "bpr/core/agent_activity.hpp"
#include "bpr/core/agent_grant.hpp"
#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/agent_steering.hpp"
#include "bpr/core/author_mode.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_report.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_check.hpp"
#include "bpr/core/local_draft_history.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/local_draft_tour.hpp"
#include "bpr/core/local_tour_view.hpp"
#include "bpr/core/review_cycle_views.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief The desktop's local PR draft surface host (RFC-BPR-0108,
/// [[BPR-2021]]): Prepare pull request, In preparation, the draft's
/// Changes and notes, refresh, discard, and the harness handoff.
/// \details Every store, workspace and Git call runs on the effect lane;
/// every projection is published on the decision lane. A late completion for
/// a draft that is no longer open is dropped. No account, agent or network
/// is needed for anything here.
namespace bpr::application {
	/// \brief What opening a worktree did.
	enum class local_draft_open_outcome : std::uint8_t {
		/// The draft for this worktree and branch was resumed.
		resumed,
		/// A new draft was created with its first candidate.
		created,
		/// The target is not settled; the author chooses it.
		choose_target,
		/// The worktree has a draft that moved here: an explicit rebind.
		moved,
		/// Nothing can be prepared yet; `recovery` says why.
		recovery,
	};
	[[nodiscard]] auto name(local_draft_open_outcome aOutcome) noexcept -> std::string_view;

	/// \brief Why a worktree cannot be prepared yet. The specific task, not a
	/// general failure.
	enum class local_draft_recovery : std::uint8_t {
		none,
		/// A folder or file without Git: Review Cycles reviews it.
		not_git,
		/// The location could not be read.
		unreadable,
		/// The repository uses a format these readers decline.
		repository,
		detached_head,
		unborn_branch,
		/// The remotes do not reach a hosted repository; see the chain refusal.
		remote_chain,
		/// The target branch's tip is not known here or not in the objects.
		target_unavailable,
		no_common_base,
		several_bases,
		/// Git could not answer a read.
		git,
		/// The store refused; see the store error.
		store,
	};
	[[nodiscard]] auto name(local_draft_recovery aRecovery) noexcept -> std::string_view;

	/// \brief One open of a worktree, shared by the desktop and `bpr draft open`.
	struct local_draft_open_result
	{
		local_draft_open_outcome                 Outcome  = local_draft_open_outcome::recovery;
		local_draft_recovery                     Recovery = local_draft_recovery::none;
		std::optional<core::local_draft>         Draft;
		local_draft_discovery                    Discovery;
		std::optional<local_draft_store_error>   Store;
		std::optional<local_draft_capture_error> Capture;
	};

	/// \brief Opens a worktree: resumes its draft by Git-directory identity
	/// and branch, or creates one with the committed change as its first
	/// candidate. `aContext`, from a harness, becomes a note. Nothing is
	/// published and no second draft is made for the same worktree and branch.
	/// \param aNewId A fresh 32-hex identity, used only if a draft is created.
	[[nodiscard]] auto open_local_draft(local_draft_store& aStore, workspace_source_port& aSource, local_draft_git_port& aGit, std::string_view aLocation,
										const std::optional<std::string>& aContext, core::local_draft_id aNewId, std::int64_t aNow, std::stop_token aStop)
		-> std::expected<local_draft_open_result, local_draft_open_error>;

	/// \brief Home's rows: In preparation, and the marks on pull request rows.
	struct local_draft_home_row
	{
		core::local_draft_id Id;
		std::string          Title;
		/// `OWNER/NAME`.
		std::string  Repository;
		std::string  Branch;
		std::int64_t Updated = 0;
		/// [[BPR-2691]]. What the row says the draft is: Local, or its pull
		/// request on GitHub.
		core::preparation_row Shown;
		auto                  operator<=>(const local_draft_home_row&) const = default;
	};
	struct local_draft_mark
	{
		core::local_draft_id Id;
		std::string          Host;
		std::string          Owner;
		std::string          Name;
		std::uint64_t        Number = 0;
		/// [[BPR-2510]]. The draft's worktree and branch, so the pull
		/// request's row can check it is still there before offering it.
		std::string Location;
		std::string Branch;
		/// [[BPR-2550]]. What the draft holds that GitHub does not have; the
		/// row is marked Unpublished, and offers Open Local Preparation, only
		/// while `Unpublished.any()`. Every association is still a mark: the
		/// pull request's other paths (its tour's carry, Address feedback, the
		/// worktree it is checked out in) find its draft here.
		core::draft_unpublished Unpublished;
		/// [[BPR-2591]]. On GitHub by association alone (the pull request was
		/// opened into the draft's worktree, not created from it): its tour
		/// goes onto the pull request only through Publish….
		bool AssociatedOnly                             = false;
		auto operator<=>(const local_draft_mark&) const = default;
	};
	struct local_draft_home_projection
	{
		std::vector<local_draft_home_row> InPreparation;
		std::vector<local_draft_mark>     Marks;
		/// The store could not be read.
		bool Unavailable                                           = false;
		auto operator<=>(const local_draft_home_projection&) const = default;
	};

	enum class local_draft_stage : std::uint8_t {
		closed,
		/// Reading the worktree.
		opening,
		/// A draft (or a recovery for the chosen worktree) is shown.
		open,
	};

	/// \brief The file the Changes area shows.
	struct local_draft_file_view
	{
		std::string                       Path;
		core::draft_change                Change = core::draft_change::modified;
		review_material_status            Status = review_material_status::failure;
		std::vector<core::cycle_diff_row> Rows;
		core::diff_reason_code            Reason = core::diff_reason_code::none;
		/// The same comparison as the pull request window's diff viewer shows it.
		std::shared_ptr<const local_presentation> Presented;
		auto                                      operator<=>(const local_draft_file_view&) const = default;
	};

	/// \brief RFC-BPR-0110. A question about a local draft, as the page asks it.
	struct local_draft_question
	{
		std::string         Thread{ core::local_change_thread };
		core::local_subject Subject = core::local_subject::whole_change;
		std::uint64_t       Stop    = 0;
		/// Attached lines of the latest candidate (new side), when the subject is lines.
		std::string   LinesPath;
		std::uint32_t FirstLine = 0;
		std::uint32_t LastLine  = 0;
		std::string   Text;
		/// The agent entry's identity and name, and the profile it runs.
		std::string   Agent;
		std::string   AgentName;
		std::uint64_t Profile = 0;
		/// The prompt purpose's effective text and version.
		std::string Instructions;
		std::string Version;
		/// [[BPR-2140]]. Where the instructions go (the agent's switch).
		core::agent_instruction_delivery Delivery = core::agent_instruction_delivery::system_prompt;
		/// RFC-BPR-0115 ([[BPR-2069]]). The run's details the author's turn
		/// keeps: Review my change names its Self-review prompt here.
		std::string Brief;
		/// RFC-BPR-0115 ([[BPR-2069]]). Check the fix's Local comment: the
		/// answer's claim is recorded on it as the agent's claim. Zero for any
		/// other question.
		std::uint64_t CheckNote = 0;
		/// RFC-BPR-0123 ([[BPR-2108]]). Marked quoted data sent after the
		/// question and kept on no turn.
		std::string Data;
		/// RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback: the items asked
		/// about, with what was latest on each. The answer's verdicts are kept
		/// as the draft's evaluation, in the same write as its turns. Empty
		/// for any other question.
		std::vector<core::feedback_asked_item> Evaluation;
		/// RFC-BPR-0145 ([[BPR-2571]]). An Iterate… round's words, kept with
		/// the revised evaluation. Empty for a first evaluation.
		std::string EvaluationWords;
		/// RFC-BPR-0123 ([[BPR-2109]]). Check the fix on feedback items: the
		/// items asked about; the answer's claims are kept on their reports.
		/// Empty for any other question.
		std::vector<std::string> FeedbackCheck;
		/// RFC-BPR-0123 ([[BPR-2110]]). Draft replies: the items asked
		/// about. The answer's replies are published
		/// (`local_draft_workbench_projection::DraftedReplies`) for the pull
		/// request's own drafts; nothing is posted. Empty for any other question.
		std::vector<core::feedback_asked_item> FeedbackReplies;
		/// [[BPR-2634]], [[BPR-2639]]. Suggest an answer, for one item or
		/// for all (Address all): what the ask covers, with `Evaluation`
		/// naming its items. The answer's verdicts join the draft's
		/// evaluation for those items and leave every other item's as they
		/// were. None for any other question.
		std::optional<core::feedback_suggestion_scope> Suggestion;
		/// The request the host began for it (`core::begin_feedback_suggestions`);
		/// set by the host, never by the asker.
		std::uint64_t SuggestionRequest = 0U;
		bool          AcceptsProposals  = true;
	};

	/// \brief RFC-BPR-0120. What a run of the draft's agent is for: a
	/// question, a check's plan, or a check's run.
	enum class local_check_mode : std::uint8_t {
		none,
		/// Read-only tools in the check copy; nothing runs.
		plan,
		/// The check copy, with the draft's grants for this agent.
		run,
	};

	/// \brief One run of an agent for a local draft: tool-free, with only the
	/// request's text as its input (the candidate's captured bytes, never the
	/// worktree); or, for a check (RFC-BPR-0120), in the candidate's check
	/// copy, never the worktree either.
	struct local_draft_agent_run
	{
		std::string   Agent;
		std::string   AgentName;
		std::uint64_t Profile = 0;
		std::string   Prompt;
		/// [[BPR-2140]]. The prompt purpose's instructions, apart from
		/// `Prompt`: the agent's system prompt unless its switch says
		/// otherwise.
		std::string Instructions;
		/// [[BPR-2138]]. The launch path: the draft's discussion, its first
		/// description (fresh) or its commit message (fresh).
		core::agent_run_path Path = core::agent_run_path::local_draft_discussion;
		/// [[BPR-2138]]. The discussion's saved session to resume; empty
		/// starts one. Only a resumed path has one.
		std::string Handle;
		/// The draft's identity: the runner keeps one empty folder per draft
		/// for its resumed sessions.
		std::string Draft;
		/// [[BPR-2154]]. The discussion question's number in this workbench
		/// (`local_draft_workbench_projection::AskingRun`); zero for any other
		/// run. A numbered question runs on a kept connection named
		/// `local_draft_native_conversation(Draft, Run)`, so it can be steered.
		std::uint64_t Run = 0;
		/// [[BPR-2140]]. Where `Instructions` go (the agent's switch).
		core::agent_instruction_delivery Delivery = core::agent_instruction_delivery::system_prompt;
		/// RFC-BPR-0120. A check's plan or run, and the copy it runs in.
		local_check_mode Check = local_check_mode::none;
		std::string      Folder;
		/// The scratch folder granted, when Use scratch folder is on; empty: none.
		std::string Scratch;
		/// Allow build and run tests is on: the copy is the build workspace.
		bool Builds = false;
		/// RFC-BPR-0115 ([[BPR-2068]]). A change run: in the draft's own
		/// worktree (`Folder`), under the Edits this worktree grant, never a
		/// check copy. Its session is the draft's Changes session.
		bool Change = false;
		/// [[BPR-2602]], RFC-BPR-0115's history runs. A change run that may
		/// also run the author's Git in the worktree: fetch, merge and commit,
		/// never push (`agent_launch_grant::AuthorGit`).
		bool Git = false;
		/// Only Squash and Rebase may run rebase.
		bool RewriteHistory = false;
		/// The scratch folder limit as set, for the agent's instruction.
		std::uint32_t ScratchLimitMiB = core::default_agent_scratch_limit_mib;
		/// What the run does as it does it, on the agent lane.
		std::function<void(const core::agent_turn_activity&)> Progress;
		/// [[BPR-2154]]. A message steered into the run as it is written, on
		/// the agent lane.
		std::function<void(core::agent_steered_message)> Steered;
	};
	/// \brief [[BPR-2154]], RFC-BPR-0126 AC05. A message steered into a
	/// discussion question while it ran: its input identity, the author's
	/// words, and how the run's end settled it.
	struct local_draft_steered
	{
		std::string Identity;
		std::string Text;
		/// How many of the agent's steps came before it.
		std::uint32_t                 AfterSteps                                    = 0U;
		core::agent_steer_disposition Disposition                                   = core::agent_steer_disposition::unknown;
		auto                          operator<=>(const local_draft_steered&) const = default;
	};

	/// \brief [[BPR-2154]]. The kept connection a discussion question runs
	/// on, by the draft and the question's number: the runner names it, and
	/// a Steer for that question goes to it.
	[[nodiscard]] inline auto local_draft_native_conversation(const std::string_view aDraft, const std::uint64_t aRun) -> std::string
	{
		return "local-draft/" + std::string{ aDraft } + "/" + std::to_string(aRun);
	}

	struct local_draft_agent_answer
	{
		bool        Answered = false;
		std::string Text;
		/// [[BPR-2138]]. The session the run kept, to resume next turn.
		std::string                  Handle;
		std::optional<std::uint64_t> CostMicros;
		/// Why it did not answer, in the person's words.
		std::string Failure;
		/// RFC-BPR-0120. The commands the agent's activity listed, in order.
		std::vector<std::string> Commands;
		/// Stop ended it.
		bool Stopped = false;
		/// [[BPR-2154]]. The messages steered into it, in order.
		std::vector<local_draft_steered> Steered;
	};

	/// \brief RFC-BPR-0120. Plan a check… or Run, as the page asks it: the
	/// author's words (none: the agent chooses), the agent, and
	/// `local-draft.run-check`'s effective text and version.
	struct local_check_question
	{
		std::string                      Words;
		std::string                      Agent;
		std::string                      AgentName;
		std::uint64_t                    Profile = 0;
		std::string                      Instructions;
		std::string                      Version;
		core::agent_instruction_delivery Delivery = core::agent_instruction_delivery::system_prompt;
	};
	/// \brief Runs one question; blocking, on the agent lane, stoppable.
	using local_draft_agent_runner = std::function<local_draft_agent_answer(const local_draft_agent_run&, std::stop_token)>;

	/// \brief What the last request sent (RFC-BPR-0110's disclosed coverage).
	struct local_draft_request_coverage
	{
		std::size_t FilesSent                                              = 0;
		std::size_t FilesTotal                                             = 0;
		std::size_t Replayed                                               = 0;
		std::size_t Omitted                                                = 0;
		auto        operator<=>(const local_draft_request_coverage&) const = default;
	};

	/// \brief RFC-BPR-0111. Create draft PR… as the page shows it.
	struct local_draft_publishing_view
	{
		/// An account that can create pull requests is signed in.
		bool AccountAvailable = false;
		/// GitHub is being read for the plan.
		bool Checking = false;
		/// The creation (or a recovery read) is under way.
		bool Creating = false;
		/// The last check ran, for the latest candidate. [[BPR-2629]]. A new
		/// candidate was not checked: what the read said is forgotten with it.
		bool                      Checked = false;
		core::hosted_branch_state Branch  = core::hosted_branch_state::unobserved;
		/// The push to run, when the hosted branch is not the candidate.
		std::optional<core::named_push>                Push;
		std::optional<core::local_publication_refusal> Refusal;
		std::optional<core::local_publication_link>    Existing;
		/// The recorded plan in words, and the digest Create confirms.
		std::string Preview;
		std::string Digest;
		/// Where GitHub shows the linked pull request, as text to read and copy.
		std::string Linked;
		/// What GitHub's answer was, in the author's words, when it failed.
		std::string Failure;
		auto        operator<=>(const local_draft_publishing_view&) const = default;
	};

	/// \brief [[BPR-2033]], RFC-BPR-0112. Where a companion's request and
	/// answer files live, and their reading and writing on the effect lane.
	/// Nothing here starts a program.
	class workflow_exchange_port
	{
	public:
		virtual ~workflow_exchange_port() = default;
		struct paths
		{
			std::string Request;
			std::string Response;
			auto        operator<=>(const paths&) const = default;
		};
		/// \brief The files for one invocation; computing them touches nothing.
		[[nodiscard]] virtual auto locate(std::string_view aDraft, std::uint64_t aInvocation) const -> paths = 0;
		/// \brief Writes the request, making its folder; false when it cannot.
		[[nodiscard]] virtual auto write_request(const paths& aPaths, std::string_view aBytes) -> bool = 0;
		/// \brief The answer's bytes, at most `aLimit` + 1 of them; none when
		/// there is no answer file yet or it cannot be read.
		[[nodiscard]] virtual auto read_response(const paths& aPaths, std::size_t aLimit) -> std::optional<std::string> = 0;
	};

	/// \brief [[BPR-2032]]. What the profile has for workflows, read on the effect lane.
	struct local_draft_workflow_profile
	{
		std::vector<core::local_workflow> Workflows;
		/// The profile's agents by name.
		std::vector<std::string> Agents;
		/// Bound programs that are executable files now (the host looked).
		std::vector<std::string> Programs;
		auto                     operator<=>(const local_draft_workflow_profile&) const = default;
	};
	using local_draft_workflow_source = std::function<local_draft_workflow_profile()>;

	/// \brief One action as the Workflow area shows it.
	struct local_draft_workflow_action_view
	{
		core::workflow_action                       Action;
		core::workflow_prerequisite                 Prerequisite = core::workflow_prerequisite::ready;
		std::optional<core::workflow_action_record> Record;
		/// An agent action's agent, by name.
		std::string AgentName;
		/// A handed-off command action: the exact argument array, the line to
		/// paste, and the exchange files.
		std::vector<std::string> Command;
		std::string              CommandLine;
		std::string              RequestPath;
		std::string              ResponsePath;
		auto                     operator<=>(const local_draft_workflow_action_view&) const = default;
	};
	struct local_draft_workflow_option
	{
		std::string Id;
		std::string Name;
		std::string Origin;
		auto        operator<=>(const local_draft_workflow_option&) const = default;
	};
	/// \brief RFC-BPR-0112. The draft's Workflow area.
	struct local_draft_workflow_view
	{
		/// The profile's workflows the author may select.
		std::vector<local_draft_workflow_option> Available;
		/// The profile has another revision of the selected workflow.
		bool                                          UpdateAvailable = false;
		std::vector<local_draft_workflow_action_view> Actions;
		std::vector<core::check_status>               Checks;
		std::optional<core::workflow_refusal>         Refusal;
		/// Why the last answer could not be read, in the author's words.
		std::string Failure;
		auto        operator<=>(const local_draft_workflow_view&) const = default;
	};

	struct local_draft_workbench_projection
	{
		local_draft_stage        Stage    = local_draft_stage::closed;
		local_draft_open_outcome Outcome  = local_draft_open_outcome::recovery;
		local_draft_recovery     Recovery = local_draft_recovery::none;
		std::string              Location;
		/// The draft, when one exists (resumed, created or moved).
		std::optional<core::local_draft> Draft;
		/// [[BPR-2563]]. Provenance for the preview in Draft->Evaluation.
		/// Neither is written to the local store by preparation.
		std::optional<core::babysat_preparation_run> PreparedFeedback;
		/// The candidate shown, by ordinal.
		std::uint64_t Shown = 0;
		/// What the worktree shows now, for the header and the working edits.
		std::string                               Branch;
		core::source_state                        Source = core::source_state::unreadable;
		std::optional<core::chosen_target>        Target;
		std::vector<core::local_remote_hop>       Chain;
		std::optional<core::remote_chain_refused> ChainRefusal;
		std::optional<core::target_selection>     Selection;
		std::optional<core::git_commit_oid>       Head;
		std::optional<core::git_commit_oid>       TargetTip;
		core::local_draft_comparison              Comparison;
		std::vector<core::working_file>           Working;
		/// Working files the next capture includes.
		std::vector<std::string> Included;
		bool                     ScanIncomplete     = false;
		std::uint64_t            FilteredUncompared = 0;
		/// The worktree differs from the shown candidate: Refresh records a successor.
		bool RefreshOffered = false;
		/// The worktree could not be read when the draft was resumed; the
		/// stored candidates remain readable.
		bool WorktreeMissing = false;
		/// How the worktree read now relates to the draft: anything but
		/// `same` leaves the draft as it is and records nothing.
		core::worktree_match                     Match = core::worktree_match::same;
		std::optional<local_draft_file_view>     File;
		std::optional<local_draft_store_error>   Store;
		std::optional<local_draft_capture_error> Capture;
		std::optional<publication_git_error>     Git;
		/// RFC-BPR-0110. The last description or tour edit the draft refused.
		std::optional<core::preparation_refusal> PreparationRefusal;
		/// An agent can be asked: a runner is composed.
		bool AgentAvailable = false;
		/// A question is with the agent, on this thread.
		bool        Asking = false;
		std::string AskingThread;
		std::string AskingText;
		/// [[BPR-2154]]. The discussion question with the agent, by its
		/// number (`local_draft_agent_run::Run`); zero for none, a check or
		/// an action.
		std::uint64_t AskingRun = 0;
		/// [[BPR-2154]] (look queue-tour-v002). What was steered into it so
		/// far, in order, as each was written.
		std::vector<core::agent_steered_message> AskingSteered;
		/// [[BPR-2154]]. The last discussion question that ended, by its
		/// number, and the messages steered into it, settled.
		std::uint64_t                    AnsweredRun = 0;
		std::vector<local_draft_steered> AnsweredSteers;
		/// Why the last question was not answered.
		std::string AskFailure;
		/// RFC-BPR-0120. What is with the agent is a check's plan or run.
		local_check_mode Checking = local_check_mode::none;
		/// Check copies can be made: a scratch root is composed.
		bool                                        ChecksAvailable = false;
		std::optional<local_draft_request_coverage> Coverage;
		/// RFC-BPR-0111. Create draft PR….
		local_draft_publishing_view Publishing;
		/// RFC-BPR-0112. The selected workflow and its actions.
		local_draft_workflow_view Workflow;
		/// RFC-BPR-0122 ([[BPR-2106]]). Where Feedback's conversations are on
		/// the latest candidate, as last asked (`place_feedback`), with the
		/// anchors they answer so a changed question is asked again.
		std::vector<core::feedback_item_anchor> FeedbackAnchors;
		std::vector<core::feedback_placement>   FeedbackPlacements;
		/// RFC-BPR-0123 ([[BPR-2110]]). The replies the last Draft replies
		/// answer drafted, and that answer's run: a new run is new replies for
		/// the composition to keep as the pull request's drafts.
		std::vector<core::feedback_drafted_reply> DraftedReplies;
		/// RFC-BPR-0145 ([[BPR-2572]]). The commit's words that answer gave,
		/// for the commit box.
		std::optional<core::commit_message_suggestion> DraftedCommit;
		std::uint64_t                                  DraftedRepliesRun = 0;
		/// [[BPR-2634]]. The request for suggestions with the agent: its
		/// identity and the items it asks about. None when no such request
		/// is in force.
		std::optional<core::feedback_suggestion_request> Suggesting;
		/// A write lost to another writer was re-read.
		bool Reread                                                     = false;
		bool Busy                                                       = false;
		auto operator<=>(const local_draft_workbench_projection&) const = default;
	};

	class local_draft_workbench_port
	{
	public:
		virtual ~local_draft_workbench_port() = default;

		virtual void publish(const local_draft_workbench_projection& aProjection) = 0;
		virtual void publish(const local_draft_home_projection& aHome)            = 0;
		/// \brief RFC-BPR-0120, RFC-BPR-0103. A running check's activity, as
		/// it happens; none once it ends.
		virtual void publish_check_activity(const std::optional<core::agent_turn_activity>& aActivity) { static_cast<void>(aActivity); }
	};

	/// \brief Makes the isolated Git reader on the effect lane, at first use.
	using local_draft_git_factory = std::function<publication_git_result<std::unique_ptr<local_draft_git_port>>(std::stop_token)>;

	class local_draft_workbench final
	{
	public:
		/// \param aStore Opened on the effect lane at first use; null when
		/// the profile's store cannot be opened.
		/// \param aSeed Seeds new draft identities.
		/// \param aNow Seconds since the epoch.
		local_draft_workbench(std::function<std::unique_ptr<local_draft_store>()> aStore, workspace_source_port& aSource, local_draft_git_factory aGit, effect_executor& aEffects,
							  decision_executor& aDecisions, local_draft_workbench_port& aPort, const std::array<std::uint8_t, 32>& aSeed, std::function<std::int64_t()> aNow,
							  std::shared_ptr<diff_line_matcher_port> aMatcher = nullptr);
		~local_draft_workbench();
		local_draft_workbench(const local_draft_workbench&)                    = delete;
		auto operator=(const local_draft_workbench&) -> local_draft_workbench& = delete;
		local_draft_workbench(local_draft_workbench&&)                         = delete;
		auto operator=(local_draft_workbench&&) -> local_draft_workbench&      = delete;

		/// \brief Publishes Home's rows again.
		void refresh_home();
		/// \brief [[BPR-2550]]. The store the pull requests' own tours are
		/// kept in, opened on the effect lane at each Home refresh: a marked
		/// pull request's tour, published or not, decides whether its tour is
		/// unpublished. None: only the drafts' own tours are read.
		void set_pull_request_tours(std::function<std::unique_ptr<review_tour_store>()> aStore);
		/// \brief Prepare pull request: opens the chosen worktree.
		void open_location(std::string aLocation, std::optional<std::string> aContext = std::nullopt);
		/// \brief Resumes a draft from In preparation or a pull request's mark.
		/// \param aObserved [[BPR-2593]]. What was just read of the draft's
		/// worktree, used instead of reading it again when it is of the
		/// draft's worktree and target.
		void resume(core::local_draft_id aId, std::optional<local_draft_discovery> aObserved = std::nullopt);
		/// \brief The author's choice of target.
		void choose_target(core::local_draft_target aTarget);
		/// \brief Includes or leaves out one working file in the next capture.
		void include(std::string aPath, bool aIncluded);
		/// \brief RFC-BPR-0113 AC04. A file of the worktree was saved: reads
		/// the worktree again and selects that file for the next capture, so
		/// Refresh offers a successor holding the saved bytes. The current
		/// candidate, its notes, evidence and tour are untouched.
		void observe_saved(std::string aPath);
		/// \brief Observes the worktree again and records a successor
		/// candidate with the included files when anything differs.
		void refresh();
		/// \brief [[BPR-2674]]. The author's own Git read the worktree again
		/// and found its branch at `aHead`. A head the latest capture is not
		/// at is read here, once per head, and `core::decide_candidate_follow`
		/// says what the read does: a pull request's worktree is captured as a
		/// successor without a press, and anything else offers Refresh. Does
		/// nothing while a question is with an agent; ask again when it ends.
		void follow(const std::optional<core::git_commit_oid>& aHead);
		/// \brief Shows an earlier or later candidate; it stays as captured.
		void show_candidate(std::uint64_t aOrdinal);
		void open_file(std::string aPath);
		void add_note(std::string aText, std::string aPath);
		/// \brief RFC-BPR-0115 ([[BPR-2068]]). A change run ended: its
		/// question and the agent's answer become turns of the draft's
		/// Changes session, which keeps the agent's handle to resume.
		/// RFC-BPR-0115 ([[BPR-2069]]): a Fix on a Local comment
		/// (`aFixedNote`) is recorded on it in the same write, so the next
		/// candidate captured holds it.
		/// RFC-BPR-0123 ([[BPR-2109]]): a feedback fix run's report per item
		/// (`aFeedbackFix`) is kept as the draft's fix report in the same write.
		/// RFC-BPR-0145 ([[BPR-2572]]): with `aFeedbackWords`, the run was
		/// Iterate… on the result, and the words are kept with the report.
		void record_change_turns(std::string aAgent, std::string aAgentName, std::string aQuestion, std::string aAnswer, std::string aHandle, std::optional<std::uint64_t> aCost,
								 std::uint64_t aFixedNote = 0U, std::vector<core::feedback_fix_item> aFeedbackFix = { }, std::optional<std::string> aFeedbackWords = std::nullopt, std::optional<core::history_result> aHistory = std::nullopt, const core::feedback_observed_files& aFeedbackFiles = { });
		void reverted_feedback_file(const std::string& aPath);
		void remove_note(std::uint64_t aNote);
		/// \brief RFC-BPR-0115 ([[BPR-2069]]). Keep local or Keep all local:
		/// the findings become Local comments of agent origin in one write.
		/// Returns how many were made (a finding kept already is passed
		/// over), or why the draft refused; nothing is written on a refusal.
		[[nodiscard]] auto keep_local(std::vector<core::local_comment_input> aInputs) -> std::expected<std::size_t, core::draft_refusal>;
		/// \brief Keep all local's Undo: removes the Local comments kept from
		/// these findings. Returns how many.
		[[nodiscard]] auto unkeep_local(std::vector<core::local_note_source> aSources) -> std::expected<std::size_t, core::draft_refusal>;
		/// \brief Only the author resolves a Local comment, or opens it again.
		void resolve_note(std::uint64_t aNote, bool aResolved);
		/// \brief RFC-BPR-0122 ([[BPR-2106]]). Chooses, or with none clears,
		/// a feedback item's private disposition: the draft changes, and
		/// nothing is sent anywhere.
		void set_feedback_disposition(std::string aItem, std::optional<core::feedback_disposition> aDisposition, std::string aSeen);
		/// \brief RFC-BPR-0123 ([[BPR-2108]]). Accept the evaluation's
		/// proposals for the items named, of the list shown, in one write.
		/// Returns how many were accepted.
		/// [[BPR-2563]]. An empty list also withdraws discarded answers.
		void set_prepared_feedback(std::vector<core::babysat_preparation_run> aAnswers);
		auto accept_feedback(const core::feedback_list& aList, std::vector<std::string> aItems) -> std::size_t;
		/// \brief RFC-BPR-0145 ([[BPR-2571]]) AC02. The author's answer to an
		/// item the evaluation proposed Needs your answer; empty takes it back.
		void answer_feedback(std::string aItem, std::string aText);
		/// \brief RFC-BPR-0124 ([[BPR-2112]]). Keeps the response being
		/// published, step by step, so a stopped one resumes with what remains.
		void record_feedback_response(core::feedback_response_record aRecord, std::function<void(bool)> aSaved = { });
		/// \brief RFC-BPR-0122 ([[BPR-2106]]). Places each anchor on the
		/// latest candidate: the reviewer's lines are read from the anchor's
		/// commit in the worktree's objects, the candidate's from the store
		/// or its head. Nothing is fetched; an object the worktree lacks
		/// leaves its item unread.
		void place_feedback(std::vector<core::feedback_item_anchor> aAnchors);
		void rename(std::string aTitle);
		// RFC-BPR-0110: the description and the tour. Nothing here publishes.
		void save_description(std::string aTitle, std::string aBody);
		/// \brief Copies a passage into the description, deliberately.
		void transfer_to_description(std::string aPassage);
		/// \brief A stop on lines of the latest candidate's new side.
		void add_stop(std::string aPath, std::uint32_t aFirst, std::uint32_t aLast, std::string aTitle, std::string aText);
		/// \brief Save: the text, and new lines when `aPath` is not empty. Signs the stop off.
		void save_stop(std::uint64_t aStop, std::string aTitle, std::string aText, std::string aPath = { }, std::uint32_t aFirst = 0, std::uint32_t aLast = 0);
		/// \brief The Tour panel's typing, and Use Selected Lines with a path:
		/// the stop's title and text (and lines) saved, not accepted.
		void edit_stop(std::uint64_t aStop, std::string aTitle, std::string aText, std::string aPath = { }, std::uint32_t aFirst = 0, std::uint32_t aLast = 0);
		void accept_stop(std::uint64_t aStop);
		void unaccept_stop(std::uint64_t aStop);
		void remove_stop(std::uint64_t aStop);
		void move_stop(std::uint64_t aStop, std::size_t aIndex);
		void decide_proposal(std::uint64_t aProposal, bool aAccept);
		/// \brief Composes the agent runs (null: no agent can be asked).
		void set_agent(local_draft_agent_runner aRunner, effect_executor* aLane);
		void ask(local_draft_question aQuestion);
		void stop_asking();
		/// \brief New session: the open conversation ends and stays readable.
		void new_session(std::uint64_t aConversation);
		// RFC-BPR-0120: a check. Nothing runs on open, refresh or a new candidate.
		/// \brief Composes check copies, and the most bytes one may hold (the
		/// scratch folder limit); null leaves Plan a check… unavailable.
		void set_check_copies(local_check_copy_port* aCopies, std::function<std::uint64_t()> aLimitBytes);
		/// \brief Plan a check…: the agent reads the latest candidate's check
		/// copy with read-only tools and answers with a plan card.
		void plan_check(local_check_question aQuestion);
		/// \brief Run on the plan card at turn `aTurn` of `aConversation`, or,
		/// with `aAgain`, Run again on that report's plan: in the check copy
		/// of the latest candidate.
		void run_check(std::uint64_t aConversation, std::size_t aTurn, local_check_question aQuestion, bool aAgain);
		/// \brief Discard on a plan card.
		void discard_check(std::uint64_t aConversation, std::size_t aTurn);
		/// \brief Remembers an agent's two grants for this draft.
		void set_check_grants(core::local_check_grants aGrants);
		// RFC-BPR-0111: Create draft PR…. BPR pushes nothing.
		/// \brief The account creation acts as, asked each time, and the lane
		/// its GitHub calls run on, apart from every review submission.
		void set_publishing(std::function<std::optional<github_publication_account>()> aAccount, effect_executor* aLane);
		/// \brief Reads GitHub and records the plan for the latest candidate.
		void check_publication(bool aTour);
		/// \brief The author's confirmation of the plan they saw, by its digest.
		void create_pull_request(std::string aDigest);
		/// \brief Reads GitHub after a lost answer. Sends nothing.
		void recover_publication();
		/// \brief Associates the open pull request from the draft's branch the check found.
		void associate_pull_request(std::uint64_t aNumber);
		void cancel_publication();

		/// \brief [[BPR-2032]], [[BPR-2033]], [[BPR-2034]], RFC-BPR-0112.
		/// Composes optional workflows; without them the draft has none and
		/// nothing else changes.
		void set_workflows(local_draft_workflow_source aSource, workflow_exchange_port* aExchange);
		/// \brief Reads the profile's workflows again (after Settings changed them).
		void reload_workflows();
		/// \brief Selects a workflow for this draft by ID, or none.
		void select_workflow(std::optional<std::string> aId);
		void accept_workflow_update();
		void choose_publisher(core::workflow_publisher aPublisher);
		/// \brief Hands a preparation action off: records the invocation and
		/// writes its request. `aAnswer` continues the companion's question.
		void hand_off(std::string aAction, std::string aAnswer = { });
		/// \brief Asks an agent action's agent (its prompt and the workflow's
		/// guidance, in the tool-free lane); `aQuestion` names the agent.
		void ask_for_action(std::string aAction, local_draft_question aQuestion);
		/// \brief Reads the action's answer file and admits it.
		void read_answer(std::string aAction);
		/// \brief The author's record that a handoff's answer was lost.
		void mark_lost(std::string aAction);
		/// \brief Hands the recorded plan (confirmed by its digest) to the workflow's publisher.
		void hand_off_publication(std::string aAction, std::string aDigest);
		/// \brief Reads GitHub after an external publication handoff.
		void reconcile_publication(std::string aAction);
		void hand_off_follow_up(std::string aAction);
		void reconcile_follow_up(std::string aAction);
		/// \brief Confirms the rebind a moved worktree offered.
		/// \brief RFC-BPR-0111's tour follow-up, its private half: draft
		/// `aDraft`'s tour carried onto its pull request's empty tour draft
		/// `aTarget`. Its stops anchor at the pull request's head only when
		/// the latest candidate is that head's commit with no working files
		/// (the bytes the author pushed); otherwise every stop comes without
		/// lines. `aDone` is told on the decision lane; nothing when the
		/// draft cannot be read.
		void carry_tour(core::local_draft_id aDraft, core::review_tour aTarget, std::function<void(core::local_tour_carry)> aDone);
		/// \brief [[BPR-2591]]. Publish… for the open draft's tour, onto the
		/// pull request it is associated with: the stops' files are read as
		/// they are at `aTarget`'s head, from the worktree's own commits (never
		/// its working files), and the core decides which stops are on pushed
		/// code (`core::plan_local_tour_publication`). `aDone` is told on the
		/// decision lane; nothing when no draft is open.
		void plan_tour_publication(core::review_tour aTarget, std::function<void(core::local_tour_publication_plan)> aDone);
		void rebind();
		/// \brief Removes the open draft's private preparation. The caller
		/// has asked first. The worktree, its branches and any pull request
		/// are not touched.
		void discard();
		/// \brief Leaves the draft; nothing is lost.
		void close();

		[[nodiscard]] auto projection() const noexcept -> const local_draft_workbench_projection&;
		[[nodiscard]] auto home() const noexcept -> const local_draft_home_projection&;
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;

	private:
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
}

#endif
