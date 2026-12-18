#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_BABYSITTING_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_BABYSITTING_HPP

/// \file
/// \brief RFC-BPR-0138 ([[BPR-2551]]). Babysitting a pull request I authored:
/// the profile's babysat state, what is remembered per babysat pull request,
/// and the quiet-or-raise decision.
///
/// \details The host reads every babysat pull request on its own cycle and
/// hands each read, or the failure to read it, to `decide_babysat` with what
/// was remembered and the time it observed. The core decides, row by row of
/// the RFC's table, a **quiet note** (recorded and nothing more), a **raise**
/// (one notification, the row's sentence and a log entry), the withdrawal of
/// an earlier raise, or the end of babysitting. It reads no clock, sends no
/// request and holds no Qt type: equal inputs give equal decisions.
///
/// The first read after Babysit is turned on is the baseline. It records what
/// already holds and raises nothing: the owner was looking at the row when
/// they pressed Babysit. Every later read, including the first after the
/// application was not running, reports what changed since the last one once.
///
/// Every type here is the persisted shape: the SQLite adapter stores it as
/// it is. Enumerations are stored by value and only ever appended to.

#include "bpr/core/agent_cost.hpp"
#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/review_ledger.hpp"
#include "bpr/core/review_queue.hpp"
#include "bpr/core/review_queue_attention.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	struct update_classification;

	/// \brief At most this many pull requests are babysat per profile.
	inline constexpr std::size_t maximum_babysat_pull_requests = 8U;
	/// \brief An activity log keeps this many entries, newest last.
	inline constexpr std::size_t maximum_babysat_log_entries = 200U;
	/// \brief A babysat read carries at most this many checks, reviews and
	/// conversations each, as Home's fragment is bounded.
	inline constexpr std::size_t maximum_babysat_read_items = 50U;
	/// \brief An ended babysitting's log stays readable this long.
	inline constexpr std::int64_t babysat_log_retention_seconds = 14 * 24 * 60 * 60;
	/// \brief A round ends when this long passes with no new review or comment.
	inline constexpr std::int64_t babysat_round_quiet_seconds = 10 * 60;
	/// \brief A pull request that could not be read this long is raised.
	inline constexpr std::int64_t babysat_unreadable_raise_seconds = 30 * 60;
	/// \brief Reviewers awaited this long by default raise Still waiting.
	inline constexpr std::int64_t babysat_default_wait_seconds = 3 * 24 * 60 * 60;
	/// \brief The babysat read's cycle while a check runs or a merge state is
	/// not computed, and otherwise.
	inline constexpr std::int64_t babysat_active_cycle_seconds = 60;
	inline constexpr std::int64_t babysat_idle_cycle_seconds   = 300;
	/// \brief Two reads further apart than this left the pull request
	/// unwatched in between, and the log says for how long.
	inline constexpr std::int64_t babysat_unwatched_gap_seconds = 3 * babysat_idle_cycle_seconds;
	/// \brief Babysat reads stop while the account's remaining rate limit is
	/// under this.
	inline constexpr std::uint32_t babysat_rate_floor = 500U;
	/// \brief RFC-BPR-0139 ([[BPR-2556]]). Merge the base in is sent at most
	/// this many times in `babysat_merge_window_seconds` for one pull request.
	inline constexpr std::size_t  maximum_babysat_merges       = 6U;
	inline constexpr std::int64_t babysat_merge_window_seconds = 24 * 60 * 60;
	/// \brief RFC-BPR-0141 ([[BPR-2561]]). The profile keeps this many
	/// preparation runs, newest last.
	inline constexpr std::size_t maximum_babysat_preparation_runs = 400U;
	/// \brief The longest prepared answer a run keeps; a longer one is cut.
	inline constexpr std::size_t maximum_babysat_prepared_answer_bytes = 32U * 1024U;

	/// \brief How one check of the head concluded, as the babysat read says.
	enum class babysat_check_conclusion : std::uint8_t {
		/// Queued, or not started yet.
		pending,
		running,
		passed,
		/// Skipped or neutral: in no one's way.
		skipped,
		failed,
		/// Timed out, cancelled, or never started.
		did_not_finish,
	};

	/// \brief Whether a conclusion is a failure babysitting may raise.
	[[nodiscard]] constexpr auto babysat_check_failed(const babysat_check_conclusion aConclusion) noexcept -> bool
	{
		return aConclusion == babysat_check_conclusion::failed || aConclusion == babysat_check_conclusion::did_not_finish;
	}

	/// \brief One check of the head, with what the babysat read adds to
	/// Home's rollup.
	struct babysat_check
	{
		std::string Name;
		/// Whether this check is required for this pull request; none when the
		/// host cannot tell, and then it counts as required.
		std::optional<bool>      Required;
		babysat_check_conclusion Conclusion = babysat_check_conclusion::pending;
		/// The same-named check on the base branch's head; none when it was not
		/// read or is not there.
		std::optional<babysat_check_conclusion> OnBase;
		/// RFC-BPR-0139 ([[BPR-2555]]). The provider's own rerun of this
		/// check's failed jobs, as the host names it (a GitHub Actions job);
		/// empty when the host offers none for it. Read, never remembered.
		std::string Rerun;

		auto operator<=>(const babysat_check&) const = default;
	};

	/// \brief What one review or comment was, as the round reads it.
	enum class babysat_activity_kind : std::uint8_t {
		approval,
		changes_requested,
		/// A comment-only review.
		review,
		/// A comment in a review conversation.
		conversation_comment,
		/// A comment on the pull request outside any review conversation.
		comment,
		dismissal,
	};

	/// \brief One review or comment on the pull request.
	struct babysat_activity
	{
		/// The provider's identity for it; compared, never shown.
		std::string           Id;
		std::string           Login;
		babysat_activity_kind Kind = babysat_activity_kind::comment;
		/// Written by the babysitting account.
		bool Mine = false;
		/// GitHub reports its author as a bot.
		bool Bot = false;
		/// When it was submitted, in seconds since the epoch (UTC).
		std::int64_t At = 0;

		auto operator<=>(const babysat_activity&) const = default;
	};

	/// \brief GitHub's state of a babysat pull request.
	enum class babysat_pull_request_state : std::uint8_t {
		open,
		merged,
		closed,
	};

	/// \brief What one successful babysat read of a pull request held.
	struct babysat_read
	{
		babysat_pull_request_state State = babysat_pull_request_state::open;
		/// The head commit's identity.
		std::string Head;
		/// The base branch's name, as the log says it.
		std::string Base;
		/// When the head was pushed; none when not read.
		std::optional<std::int64_t> HeadPushedAt;
		std::vector<babysat_check>  Checks;
		queue_merge_state           Merge = queue_merge_state::unknown;
		/// GitHub's review decision; none when not read.
		std::optional<queue_review_decision> Decision;
		/// GitHub will merge the pull request when it can.
		bool AutoMerge = false;
		/// The latest reviews and comments, in any order.
		std::vector<babysat_activity> Activity;
		/// Unresolved review conversations whose latest comment is someone
		/// else's; none when they were not read.
		std::optional<std::uint32_t> AwaitingReply;
		/// Logins of the requested reviewers who have not reviewed since.
		std::vector<std::string> AwaitedReviewers;
		/// RFC-BPR-0139 ([[BPR-2555]]). The account may rerun checks in the
		/// repository (it may write there); none when not read.
		std::optional<bool> MayRerun;
		/// RFC-BPR-0139 ([[BPR-2556]]). The pull request is a draft.
		bool Draft = false;
		/// The base branch's head commit; empty when not read.
		std::string BaseHead;
		/// The repository's rules dismiss approvals when new commits are
		/// pushed to the base branch's pull requests; none when the account
		/// cannot read that rule.
		std::optional<bool> DismissesApprovals;

		auto operator<=>(const babysat_read&) const = default;
	};

	/// \brief Why a babysat read failed.
	enum class babysat_read_failure : std::uint8_t {
		/// GitHub could not be reached, or answered with an error.
		unreachable,
		/// The account's rate limit is spent.
		rate_limited,
		/// The pull request is gone, or the account can no longer read it.
		no_access,
	};

	/// \brief One babysat read or its failure, at the time the host observed it.
	struct babysat_observation
	{
		/// In seconds since the epoch (UTC), from the host.
		std::int64_t                At = 0;
		std::optional<babysat_read> Read;
		/// Meaningful only without `Read`.
		babysat_read_failure Failure = babysat_read_failure::unreachable;

		auto operator<=>(const babysat_observation&) const = default;
	};

	/// \brief RFC-BPR-0139 ([[BPR-2555]]). Rerun checks: which failed
	/// required checks babysitting reruns by itself. Stored by value.
	enum class babysat_rerun : std::uint8_t {
		never,
		/// A required check that timed out, was cancelled or did not start.
		did_not_finish,
		/// A required check with any failing conclusion, once.
		any_failed,
	};

	/// \brief What the owner chose for one babysat pull request
	/// (Babysitting options…); new ones take the profile's defaults.
	///
	/// \details RFC-BPR-0139. `Rerun` and `MergeBase` are the acts. Turning
	/// one on is the gesture that gives the babysitting grant for that pull
	/// request, the account babysitting it and that act; both are off for a
	/// newly babysat pull request whatever the defaults say.
	struct babysat_options
	{
		bool          RaiseReady        = true;
		bool          RaiseStillWaiting = true;
		std::int64_t  WaitSeconds       = babysat_default_wait_seconds;
		babysat_rerun Rerun             = babysat_rerun::never;
		bool          MergeBase         = false;
		/// RFC-BPR-0141 ([[BPR-2561]]). Agent preparation: an agent may
		/// prepare the answers I will want. On for a newly babysat pull request
		/// unless the Settings default turns it off for new ones (D07: turning
		/// Babysit on is the press). Nothing runs while no agent is set up.
		bool Prepare = true;

		auto operator<=>(const babysat_options&) const = default;
	};

	/// \brief Why a quiet note, raise, withdrawal or log entry was made.
	///
	/// \details Stored by value: append only.
	enum class babysat_reason : std::uint8_t {
		/// Lifecycle.
		started,
		stopped,
		paused,
		resumed,
		/// The baseline read: what already held when babysitting started.
		first_read,
		/// Quiet: what the table keeps quiet.
		checks_running,
		required_checks_passed,
		optional_check_failed,
		failing_also_on_base,
		check_recovered,
		new_head,
		behind,
		approved,
		comments,
		bot_comments,
		ready_with_auto_merge,
		read_failed,
		read_again,
		unwatched,
		waiting,
		/// Raises.
		failing,
		did_not_finish,
		/// A required check that also fails on the base is the last thing in
		/// the way.
		failing_last_in_way,
		conflicts,
		/// The base must be merged in and nothing else is in the way.
		must_merge_base,
		returned,
		ready,
		still_waiting,
		not_watched,
		/// Ends.
		merged,
		closed,
		lost_access,
		/// RFC-BPR-0139 ([[BPR-2555]]). Quiet: a required check is being rerun.
		rerunning,
		/// Raise: a check failed again after its rerun.
		failed_again,
		/// Quiet: a check was not rerun, and why (`Count` is a
		/// `babysat_act_refusal`).
		not_rerun,
		/// [[BPR-2556]]. Quiet: the base is being merged in.
		merging_base,
		/// Quiet: the base was merged in, and the merge commit.
		merged_base,
		/// Quiet: the base was not merged in, and why (`Count`).
		not_merged_base,
		/// Raise: the base was merged in `maximum_babysat_merges` times in a
		/// day; babysitting stops merging it until I look.
		merge_limit,
		/// Lifecycle: an act was turned on or off, or ended with the grant.
		rerun_on,
		merge_base_on,
		acts_off,
		/// Quiet: an act was sent and GitHub's answer was lost.
		act_unknown,
		/// RFC-BPR-0141 ([[BPR-2561]]). Lifecycle: Agent preparation turned
		/// on or off for the pull request.
		preparation_on,
		preparation_off,
		/// Quiet: an answer was prepared (`Names`: the kind's words, its
		/// subject and the short commit).
		prepared,
		/// Quiet: a preparation run ended without an answer (`Names` as for
		/// `prepared`; `Count` is a `babysat_preparation_outcome`).
		not_prepared,
		/// Quiet: a limit of the budget stopped preparation for now (`Count`
		/// is a `babysat_preparation_refusal`).
		preparation_limit,
		/// RFC-BPR-0144 ([[BPR-2567]]). Quiet: I pressed a button that sends
		/// one write (`Names`: the button's words and what it is about).
		pressed,
		/// Quiet: a pressed write was not sent, or GitHub refused it
		/// (`Names` as for `pressed`; `Count` is a `babysat_act_refusal`).
		press_not_sent,
		/// RFC-BPR-0140 ([[BPR-2559]]). Quiet: a reviewed pull request's new
		/// head changed nothing new to me (`Count` changed files).
		update_uninteresting,
		/// Quiet: some of its changed files are new to me.
		update_interesting,
		/// Quiet: what is new could not be told; every file is new to me.
		update_unclassified,
		/// Lifecycle: I said Show as new on the row.
		update_shown_as_new,
	};

	/// \brief Returns the stable name for the supplied value.
	[[nodiscard]] auto name(babysat_reason aReason) noexcept -> std::string_view;

	/// \brief What the core decided about one change.
	enum class babysat_decision : std::uint8_t {
		quiet,
		raise,
		/// An earlier raise no longer holds.
		withdrawn,
		/// Babysitting ended by itself.
		ended,
	};

	/// \brief One decision of `decide_babysat`.
	struct babysat_event
	{
		babysat_decision Decision = babysat_decision::quiet;
		babysat_reason   Reason   = babysat_reason::first_read;
		/// Check names, logins or a short commit id the decision is about.
		std::vector<std::string> Names;
		/// A count the decision is about (comments, checks, seconds unwatched).
		std::uint64_t Count = 0U;

		auto operator<=>(const babysat_event&) const = default;
	};

	/// \brief RFC-BPR-0139. The two acts: writes babysitting makes without a
	/// press at the time. Stored by value.
	enum class babysat_act_kind : std::uint8_t {
		rerun_check,
		merge_base,
		/// RFC-BPR-0144 ([[BPR-2567]]). Ask again: the review of the awaited
		/// reviewers requested again. Only ever pressed: no option turns it on.
		ask_again,
	};

	/// \brief One act the core decided is due: a rerun of one check's failed
	/// jobs on `Head`, or a merge of the base head `BaseHead` into the branch
	/// whose head is `Head`.
	struct babysat_act
	{
		babysat_act_kind Kind = babysat_act_kind::rerun_check;
		/// The head the act names; the provider refuses it when the branch moved.
		std::string Head;
		/// The check's name and the provider's rerun of it.
		std::string Check;
		std::string Rerun;
		/// The base head merged in.
		std::string BaseHead;
		/// RFC-BPR-0144 ([[BPR-2567]]). The logins Ask again asks, sorted.
		std::vector<std::string> Reviewers;
		/// I pressed it on the status: sent under a press's one-shot grant,
		/// not the babysitting grant, with no daily limit.
		bool Pressed = false;

		auto operator<=>(const babysat_act&) const = default;
	};

	/// \brief Why an act was not sent, or was refused. Stored by value:
	/// append only.
	enum class babysat_act_refusal : std::uint8_t {
		none,
		/// The host offers no rerun for the check (a status, another producer).
		no_rerun_offered,
		/// The account may not rerun checks in the repository.
		not_permitted,
		/// The rule to dismiss approvals on push could not be read.
		rule_unreadable,
		/// The repository dismisses approvals when commits are pushed.
		dismisses_approvals,
		/// An associated local draft has commits not on the hosted branch, or
		/// that could not be told.
		local_commits,
		/// What held is gone on the read just before: the head moved, the check
		/// passed or is running, the base no longer needs merging, a condition
		/// no longer holds.
		changed,
		/// GitHub refused it.
		refused,
		/// GitHub refused it because the branch moved.
		head_moved,
		/// It could not be sent.
		unavailable,
		/// It was sent before for this check on this head, or this base head.
		already,
		/// Babysitting was paused, stopped or ended, the act turned off or the
		/// account changed.
		no_grant,
	};

	/// \brief Rerun checks' choice as Babysitting options… names it.
	[[nodiscard]] auto label(babysat_rerun aRerun) noexcept -> std::string_view;
	[[nodiscard]] auto name(babysat_act_kind aKind) noexcept -> std::string_view;
	[[nodiscard]] auto name(babysat_act_refusal aRefusal) noexcept -> std::string_view;
	/// \brief The words of a refusal: "the account may not rerun checks here".
	[[nodiscard]] auto explanation(babysat_act_refusal aRefusal) noexcept -> std::string_view;

	/// \brief What became of one act once sent, or decided not to be.
	enum class babysat_act_outcome : std::uint8_t {
		/// Sent and GitHub answered that it is done or under way.
		sent,
		/// Not sent: the read just before said not to.
		declined,
		/// Sent and GitHub refused it.
		refused,
		/// Sent and the answer was lost: whatever GitHub did, it is never sent again.
		lost,
	};

	/// \brief An act babysitting made, kept so it is never made twice: a
	/// rerun of `Subject` on `Head`, a merge of the base head `Subject`, or
	/// the reviewers `Subject` (logins joined by commas) asked again on `Head`.
	struct babysat_act_record
	{
		babysat_act_kind    Kind = babysat_act_kind::rerun_check;
		std::string         Head;
		std::string         Subject;
		babysat_act_outcome Outcome = babysat_act_outcome::sent;
		babysat_act_refusal Why     = babysat_act_refusal::none;
		std::int64_t        At      = 0;

		auto operator<=>(const babysat_act_record&) const = default;
	};

	/// \brief A condition that held at the last read, so it is not reported
	/// twice. `Subject` is a check name, or empty.
	struct babysat_condition
	{
		babysat_reason Reason = babysat_reason::failing;
		std::string    Subject;

		auto operator<=>(const babysat_condition&) const = default;
	};

	/// \brief RFC-BPR-0140 ([[BPR-2559]]). What babysitting decided about the
	/// last update to a pull request I reviewed.
	/// \brief RFC-BPR-0140 AC07. One changed file of an update that is not
	/// new to me, and why: its receipt is carried to the new head with that
	/// origin when the review next shows it.
	struct babysat_uninteresting_file
	{
		std::string          Path;
		uninteresting_reason Reason = uninteresting_reason::same_shown_change;

		auto operator<=>(const babysat_uninteresting_file&) const = default;
	};

	struct babysat_update
	{
		/// The new head the update was decided for.
		std::string Head;
		/// The head of my returning point (my last review or Seen).
		std::string Returning;
		/// The files could be classified; false makes every file new to me.
		bool Classified = false;
		/// Files the update changed, and how many of them are new to me.
		std::uint32_t Changed     = 0U;
		std::uint32_t Interesting = 0U;
		/// The update's commits, and whether they only merged the base in.
		std::uint32_t Commits        = 0U;
		bool          OnlyMergedBase = false;
		/// The new head was marked Seen for me, and the head Seen named
		/// before, which Show as new restores.
		bool        Seen = false;
		std::string PriorSeen;
		/// I said Show as new.
		bool ShownAsNew = false;
		/// The changed files that are not new to me, sorted by path.
		std::vector<babysat_uninteresting_file> Uninteresting;

		auto operator<=>(const babysat_update&) const = default;
	};

	/// \brief What is remembered about one babysat pull request between reads.
	struct babysat_memory
	{
		/// A read has been accepted since babysitting started.
		bool        Baseline = false;
		std::string Head;
		/// Every check of `Head` as last read.
		std::vector<babysat_check> Checks;
		/// What held at the last read, sorted.
		std::vector<babysat_condition> Conditions;
		/// The identities of the reviews and comments last read, sorted.
		std::vector<std::string> SeenActivity;
		/// The newest review or comment of the current round, and whether it
		/// raised.
		std::optional<std::int64_t> RoundLastAt;
		bool                        RoundRaised = false;
		/// The latest review, comment or push seen.
		std::optional<std::int64_t> LastMovementAt;
		/// The wait Still waiting was decided for, by its last movement.
		std::optional<std::int64_t> WaitDecidedFor;
		/// The last accepted read.
		std::optional<std::int64_t> LastReadAt;
		/// The first failed read since the last accepted one.
		std::optional<std::int64_t> UnreadableSince;
		bool                        NotWatchedRaised = false;
		/// RFC-BPR-0139. Every rerun on the current head and every merge of
		/// the base in the last day, sent or not: none is made twice.
		std::vector<babysat_act_record> Acts;
		/// Merge the base in reached its limit and stops until I look.
		bool MergeBlocked = false;
		/// RFC-BPR-0140. A reviewed pull request's last update.
		std::optional<babysat_update> Update;

		auto operator<=>(const babysat_memory&) const = default;
	};

	/// \brief How babysitting ended by itself.
	enum class babysat_end : std::uint8_t {
		merged,
		closed,
		lost_access,
	};

	/// \brief What one observation decided, and what to remember next.
	struct babysat_step
	{
		babysat_memory             Memory;
		std::vector<babysat_event> Events;
		std::optional<babysat_end> End;
		/// RFC-BPR-0139. Acts due: each is confirmed on a read made just
		/// before it is sent (`confirm_babysat_act`).
		std::vector<babysat_act> Acts;

		auto operator<=>(const babysat_step&) const = default;
	};

	/// \brief RFC-BPR-0138's quiet-or-raise table, and RFC-BPR-0139's acts.
	///
	/// \details Deterministic: the same memory, observation and options give
	/// the same step. `aObservation.At` is the only time read, and only for
	/// rounds, the wait, the unreadable stretch and the limit on merges.
	[[nodiscard]] auto decide_babysat(const babysat_memory& aMemory, const babysat_observation& aObservation, const babysat_options& aOptions) -> babysat_step;

	/// \brief What a log entry records.
	enum class babysat_log_kind : std::uint8_t {
		lifecycle,
		quiet,
		raise,
		withdrawn,
	};

	/// \brief One entry of a babysat pull request's activity log: a time and
	/// words made of names, logins, counts and short commit ids, never source
	/// or comment text.
	struct babysat_log_entry
	{
		std::int64_t     At     = 0;
		babysat_log_kind Kind   = babysat_log_kind::quiet;
		babysat_reason   Reason = babysat_reason::first_read;
		std::string      Text;

		auto operator<=>(const babysat_log_entry&) const = default;
	};

	/// \brief The words of one decision. `aBase` names the base branch.
	[[nodiscard]] auto babysat_text(const babysat_event& aEvent, std::string_view aBase) -> std::string;

	// --- RFC-BPR-0141: preparation runs ([[BPR-2561]]) -------------------------

	/// \brief The closed set of questions babysitting may have an agent
	/// prepare. Stored by value: append only.
	enum class babysat_preparation_kind : std::uint8_t {
		/// RFC-BPR-0119's Why the check failed, for my pull request.
		check_failure,
		/// RFC-BPR-0123's Evaluate feedback, for my pull request with an
		/// associated local draft.
		evaluate_feedback,
		/// RFC-BPR-0116's What changed since my review.
		what_changed,
		/// RFC-BPR-0116's Was this addressed?
		was_addressed,
	};
	inline constexpr std::size_t babysat_preparation_kind_count = 4U;
	static_assert(static_cast<std::size_t>(babysat_preparation_kind::was_addressed) + 1U == babysat_preparation_kind_count,
				  "babysat_preparation_kind_count must cover every kind");

	/// \brief The budget. Whichever limit is reached first stops preparation
	/// and babysitting carries on without it. The numbers are the RFC's
	/// proposals (P15) and are settings.
	struct babysat_preparation_budget
	{
		/// Runs for one pull request in `WindowSeconds`.
		std::uint32_t PerPullRequest = 6U;
		/// Runs for the profile in `WindowSeconds`.
		std::uint32_t PerProfile    = 20U;
		std::int64_t  WindowSeconds = std::int64_t{ 24 } * 60 * 60;
		/// Reported spend for the profile in `WindowSeconds`, in billionths
		/// of a US dollar (`agent_cost`): 5.00 dollars.
		agent_cost Spend = 5ULL * 1'000'000'000ULL;
		/// A run not finished in this long is stopped.
		std::int64_t TimeoutSeconds = std::int64_t{ 5 } * 60;

		auto operator<=>(const babysat_preparation_budget&) const = default;
	};

	/// \brief How a preparation run ended. Stored by value: append only.
	enum class babysat_preparation_outcome : std::uint8_t {
		running,
		/// The agent answered: a prepared answer waits.
		answered,
		failed,
		/// Not finished in the budget's time, and stopped.
		timed_out,
		/// The agent's own usage limit stopped it.
		usage_limited,
		/// Stopping or pausing babysitting, or turning Agent preparation off,
		/// cancelled it in flight.
		cancelled,
	};

	/// The local identities asked about, retained independently of the reply.
	struct babysat_prepared_feedback
	{
		std::string                      Draft;
		std::uint64_t                    Candidate = 0U;
		std::vector<feedback_asked_item> Asked;
		auto                             operator<=>(const babysat_prepared_feedback&) const = default;
	};

	/// \brief One preparation run, recorded as started by babysitting. The
	/// record is also the once-per-subject memory: a kind, subject and head
	/// that has a record is never asked again, whatever became of the run.
	struct babysat_preparation_run
	{
		/// The profile's identity for the run; never reused.
		std::uint64_t            Id = 0U;
		pull_request_ref         Ref;
		babysat_preparation_kind Kind = babysat_preparation_kind::check_failure;
		/// What the kind asks about: a check's name, a conversation in its
		/// state, a round of feedback, an update.
		std::string Subject;
		/// The head commit it was asked about.
		std::string Head;
		/// The agent as the setup names it ("Claude Code").
		std::string                 Agent;
		std::int64_t                StartedAt = 0;
		std::optional<std::int64_t> EndedAt;
		babysat_preparation_outcome Outcome = babysat_preparation_outcome::running;
		/// What the agent reported the run cost; none when it reported none.
		std::optional<agent_cost> Cost;
		/// The time of the raise's log entry this run was prepared for; none
		/// when it was started for no raise.
		std::optional<std::int64_t> Cause;
		/// I discarded its answer.
		bool Discarded = false;
		/// RFC-BPR-0141 ([[BPR-2562]]). The prepared answer, an agent's claim,
		/// at most `maximum_babysat_prepared_answer_bytes`; empty until it is
		/// answered. Shown where it waits and read for nothing else (AC03).
		std::string Answer;
		/// [[BPR-2563]]. Only the question can name the local candidate
		/// and the item revisions. An answer cannot supply either.
		std::optional<babysat_prepared_feedback> Feedback;

		auto operator<=>(const babysat_preparation_run&) const = default;
	};

	/// \brief One babysat pull request of the profile.
	/// \brief RFC-BPR-0140 ([[BPR-2559]]). Why a pull request is babysat.
	/// Stored by value: append only.
	enum class babysat_role : std::uint8_t {
		/// I authored it: RFC-BPR-0138's raises and RFC-BPR-0139's acts.
		authored,
		/// I reviewed it: babysitting decides which files of each update are
		/// new to me, and its only raise is Not watched.
		reviewed,
	};

	struct babysat_pull_request
	{
		pull_request_ref Ref;
		babysat_role     Role = babysat_role::authored;
		babysat_options  Options;
		babysat_memory   Memory;
		/// The activity log, oldest first, at most `maximum_babysat_log_entries`.
		std::vector<babysat_log_entry> Log;
		std::int64_t                   StartedAt = 0;
		/// When babysitting ended, by itself or by Stop babysitting; its log
		/// is kept `babysat_log_retention_seconds` after.
		std::optional<std::int64_t> EndedAt;
		std::optional<babysat_end>  End;
		/// When I last opened the pull request or its log.
		std::optional<std::int64_t> LastLookedAt;
		/// The base branch's name as last read.
		std::string Base;
		/// [[BPR-2553]]. The pull request's title as Home last showed it, for
		/// the Babysitting section and the notification's title; empty when
		/// not known. The babysat read asks for no title.
		std::string Title;
		/// RFC-BPR-0140 ([[BPR-2559]]). On a reviewed pull request, my
		/// returning point: the head I last reviewed or marked Seen, and the
		/// merge base it was shown against. Empty when not known; an update
		/// then cannot be told.
		std::string ReturningHead;
		std::string ReturningBase;

		auto operator<=>(const babysat_pull_request&) const = default;
	};

	/// \brief The profile's babysitting.
	struct babysitting_state
	{
		/// Sorted by reference; ended ones stay while their log is kept.
		std::vector<babysat_pull_request> PullRequests;
		/// Pause babysitting: no babysat read for any of them.
		bool Paused = false;
		/// What new babysitting takes (Settings).
		babysat_options Defaults;
		/// RFC-BPR-0140. Babysit every pull request I review, from the moment
		/// I submit a review on it (Settings, off by default).
		bool BabysitReviewed = false;
		/// RFC-BPR-0141 ([[BPR-2561]]). Every preparation run of the profile,
		/// oldest first: at most `maximum_babysat_preparation_runs`, and none
		/// whose pull request's babysitting is gone.
		std::vector<babysat_preparation_run> Preparations;
		/// The next run's `Id`.
		std::uint64_t NextPreparation = 1U;
		/// What preparation starts was said, once per profile, at its first
		/// Babysit.
		bool PreparationStated = false;
		/// The budget (Settings).
		babysat_preparation_budget Budget;

		auto operator<=>(const babysitting_state&) const = default;
	};

	/// \brief Whether babysitting is on for one pull request (started and not
	/// ended).
	[[nodiscard]] auto babysat(const babysitting_state& aState, const pull_request_ref& aRef) noexcept -> bool;

	/// \brief How many pull requests are babysat.
	[[nodiscard]] auto babysat_count(const babysitting_state& aState) noexcept -> std::size_t;

	/// \brief Why Babysit was refused.
	enum class babysit_refusal : std::uint8_t {
		/// Only open pull requests the account authored or reviewed are
		/// babysat.
		not_authored,
		not_open,
		/// `maximum_babysat_pull_requests` are babysat already.
		limit_reached,
		already_babysat,
	};

	/// \brief Returns the stable name for the supplied value.
	[[nodiscard]] auto name(babysit_refusal aRefusal) noexcept -> std::string_view;

	/// \brief The sentence Home shows for a refusal.
	[[nodiscard]] auto explanation(babysit_refusal aRefusal) noexcept -> std::string_view;

	/// \brief What Babysit did to the profile's state.
	struct babysit_start
	{
		babysitting_state              State;
		std::optional<babysit_refusal> Refusal;
	};

	/// \brief Turns babysitting on for one open pull request the account
	/// authored or (RFC-BPR-0140) reviewed, or refuses with the reason. One I
	/// authored is babysat as authored. A pull request whose earlier
	/// babysitting ended starts again with a new log.
	[[nodiscard]] auto start_babysitting(babysitting_state aState, const pull_request_ref& aRef, bool aAuthored, bool aOpen, const babysat_options& aOptions, std::int64_t aNow,
										 bool aReviewed = false) -> babysit_start;

	/// \brief RFC-BPR-0140 ([[BPR-2559]]). Whether Babysit is offered for a
	/// row: an open pull request I authored or have submitted a review on.
	[[nodiscard]] auto babysit_offered(const queue_item& aItem) noexcept -> bool;

	/// \brief RFC-BPR-0140. I submitted a review: with the setting on, the
	/// pull request is babysat as reviewed; otherwise nothing changes. One
	/// babysat already, or past the limit, is left as it is.
	[[nodiscard]] auto babysit_on_review(babysitting_state aState, const pull_request_ref& aRef, std::int64_t aNow) -> babysitting_state;

	/// \brief Stop babysitting: ends it now and keeps its log for the
	/// retention period. Nothing for a pull request that is not babysat.
	[[nodiscard]] auto stop_babysitting(babysitting_state aState, const pull_request_ref& aRef, std::int64_t aNow) -> babysitting_state;

	/// \brief Remove from Babysitting: takes a pull request whose babysitting
	/// has ended (merged, closed, no longer readable, or stopped) off the
	/// profile now, with its log and its finished preparation runs, before
	/// the retention period would. The owner, 2026-12-17: "I should be able
	/// to remove something from babysitting once it's merged." Nothing for
	/// one still babysat, which Stop babysitting ends first, or one not held.
	[[nodiscard]] auto remove_babysitting(babysitting_state aState, const pull_request_ref& aRef) -> babysitting_state;

	/// \brief Whether Remove from Babysitting applies: the profile holds the
	/// pull request and its babysitting has ended.
	[[nodiscard]] auto babysitting_removable(const babysitting_state& aState, const pull_request_ref& aRef) noexcept -> bool;

	/// \brief Pause or resume babysitting for the whole profile, with a log
	/// entry on each babysat pull request.
	[[nodiscard]] auto pause_babysitting(babysitting_state aState, bool aPaused, std::int64_t aNow) -> babysitting_state;

	/// \brief Records that I looked at the pull request or its log.
	[[nodiscard]] auto look_at_babysat(babysitting_state aState, const pull_request_ref& aRef, std::int64_t aNow) -> babysitting_state;

	/// \brief What applying one observation did.
	struct babysat_applied
	{
		babysitting_state          State;
		std::vector<babysat_event> Events;
		/// RFC-BPR-0139. Acts due, to be confirmed on a fresh read.
		std::vector<babysat_act> Acts;
	};

	/// \brief Decides one observation for a babysat pull request and records
	/// it: memory, log entries and the end. Nothing for one that is not
	/// babysat, and nothing while babysitting is paused.
	[[nodiscard]] auto apply_babysat_observation(babysitting_state aState, const pull_request_ref& aRef, const babysat_observation& aObservation) -> babysat_applied;

	// --- RFC-BPR-0139: the acts -------------------------------------------------

	/// \brief The grant's words, where the act is turned on: "BPR may rerun a
	/// failed check on this pull request, once per check per commit."
	[[nodiscard]] auto babysat_grant_words(babysat_rerun aRerun) -> std::string;
	[[nodiscard]] auto babysat_merge_grant_words(std::string_view aBase) -> std::string;

	/// \brief Babysitting options… for one babysat pull request: records the
	/// options and logs each act turned on, with its grant's words, or off.
	/// Nothing for one that is not babysat.
	[[nodiscard]] auto set_babysat_options(babysitting_state aState, const pull_request_ref& aRef, const babysat_options& aOptions, std::int64_t aNow) -> babysitting_state;

	/// \brief The grant ends with the account: both acts are turned off for
	/// every babysat pull request of another account than `aAccount`, with a
	/// log entry.
	[[nodiscard]] auto end_babysat_grants(babysitting_state aState, std::string_view aHost, std::string_view aAccount, std::int64_t aNow) -> babysitting_state;

	/// \brief Whether one act's grant stands: babysitting is on and not
	/// paused for the pull request and the act is turned on.
	[[nodiscard]] auto babysat_act_granted(const babysitting_state& aState, const pull_request_ref& aRef, babysat_act_kind aKind) noexcept -> bool;

	/// \brief Whether an associated local draft has commits that are not on
	/// the hosted branch.
	enum class babysat_local_commits : std::uint8_t {
		/// No local draft is associated with the pull request.
		none,
		/// Every commit of the associated drafts is on the hosted branch.
		pushed,
		unpushed,
		/// It could not be told.
		unknown,
	};

	/// \brief Decides, on the read made immediately before, whether a due
	/// act may be sent: every precondition must still hold. `none` sends.
	[[nodiscard]] auto confirm_babysat_act(const babysitting_state& aState, const pull_request_ref& aRef, const babysat_act& aAct, const babysat_read& aRead,
										   babysat_local_commits aLocal, std::int64_t aNow) -> babysat_act_refusal;

	/// \brief The act is about to be sent: it is recorded, so it is never
	/// sent twice whatever GitHub answers, and logged with what is done and
	/// why.
	[[nodiscard]] auto begin_babysat_act(babysitting_state aState, const pull_request_ref& aRef, const babysat_act& aAct, std::int64_t aNow) -> babysat_applied;

	/// \brief What became of an act: the read just before declined it, or
	/// GitHub answered, refused it or the answer was lost. A declined or
	/// refused rerun raises the failure it would have prevented, with why; a
	/// declined or refused merge raises Blocked with why.
	[[nodiscard]] auto settle_babysat_act(babysitting_state aState, const pull_request_ref& aRef, const babysat_act& aAct, babysat_act_outcome aOutcome,
										  babysat_act_refusal aWhy, std::int64_t aNow) -> babysat_applied;

	// --- RFC-BPR-0140: uninteresting updates -----------------------------------

	/// \brief What the host observed of an update besides its files.
	struct babysat_update_facts
	{
		/// The head of my returning point.
		std::string Returning;
		/// The update's commits, and whether every one of them only merged
		/// the base in.
		std::uint32_t Commits        = 0U;
		bool          OnlyMergedBase = false;

		auto operator<=>(const babysat_update_facts&) const = default;
	};

	/// \brief What deciding one update did.
	struct babysat_update_step
	{
		babysitting_state State;
		/// Mark `aItem`'s head Seen for me now: every changed file is
		/// uninteresting, and Seen is mine to say (my approval, change request
		/// or comments stand; it was not dismissed and my review was not
		/// requested again). It marks no comment read.
		bool MarkSeen = false;
	};

	/// \brief Records one classified update of a reviewed babysat pull
	/// request whose row is `aItem` (its head is the update's), with one log
	/// entry. Nothing for one not babysat as reviewed, or paused.
	[[nodiscard]] auto decide_babysat_update(babysitting_state aState, const queue_item& aItem, const update_classification& aClassification, const babysat_update_facts& aFacts,
											 std::int64_t aNow) -> babysat_update_step;

	/// \brief RFC-BPR-0140. Records my returning point on a reviewed babysat
	/// pull request: `aHead` shown against the merge base `aBase`, as I
	/// reviewed it, marked it Seen or had it marked Seen for me.
	[[nodiscard]] auto note_babysat_returning(babysitting_state aState, const pull_request_ref& aRef, std::string aHead, std::string aBase) -> babysitting_state;

	/// \brief RFC-BPR-0140 AC07. Why `aPath` is not new to me at `aHead`, as
	/// babysitting decided the update to `aHead`: the review carries the
	/// file's receipt with that origin. None when the update is another
	/// head's, I said Show as new, or the file is new to me.
	[[nodiscard]] auto babysat_carry_reason(const babysitting_state& aState, const pull_request_ref& aRef, std::string_view aHead, std::string_view aPath)
		-> std::optional<uninteresting_reason>;

	/// \brief Reviewed babysat pull requests whose last read head has no
	/// decided update yet: the host reads their update next. Sorted.
	[[nodiscard]] auto babysat_updates_due(const babysitting_state& aState) -> std::vector<pull_request_ref>;

	/// \brief What Show as new on the row did.
	struct babysat_shown_as_new
	{
		babysitting_state State;
		/// The head Seen named before the automatic Seen, to restore; none
		/// when nothing was marked Seen for me.
		std::optional<std::string> RestoreSeen;
	};

	/// \brief RFC-BPR-0140 AC06. Show as new on a reviewed row: the update's
	/// automatic Seen is undone and the row says nothing more about it.
	[[nodiscard]] auto show_babysat_update_as_new(babysitting_state aState, const pull_request_ref& aRef, std::int64_t aNow) -> babysat_shown_as_new;

	/// \brief The row's sentence about the update at `aHead`: "Up to date: 3
	/// new commits only merged main. Marked seen for you.", or "4 of 11
	/// changed files are new to you."; empty for none.
	[[nodiscard]] auto babysat_update_note(const babysat_pull_request& aPullRequest, std::string_view aHead) -> std::string;

	/// \brief Whether Show as new is offered on the row: the update at
	/// `aHead` was marked Seen for me.
	[[nodiscard]] auto babysat_update_shown_as_seen(const babysat_pull_request& aPullRequest, std::string_view aHead) noexcept -> bool;
	/// \brief RFC-BPR-0144 ([[BPR-2567]]). A pressed act the read just
	/// before declined, or that could not be begun: logged with why, and
	/// nothing recorded, so babysitting's own acts are unchanged.
	[[nodiscard]] auto decline_babysat_press(babysitting_state aState, const pull_request_ref& aRef, const babysat_act& aAct, babysat_act_refusal aWhy, std::int64_t aNow)
		-> babysat_applied;

	/// \brief Drops ended babysitting whose log is past retention.
	[[nodiscard]] auto prune_babysitting(babysitting_state aState, std::int64_t aNow) -> babysitting_state;

	/// \brief Appends entries to a log and keeps its newest
	/// `maximum_babysat_log_entries`.
	void append_babysat_log(std::vector<babysat_log_entry>& aLog, std::span<const babysat_log_entry> aEntries);

	/// \brief The babysat read's next cycle: `babysat_active_cycle_seconds`
	/// while any read has a check queued or running or a merge state not
	/// computed, otherwise `babysat_idle_cycle_seconds`.
	[[nodiscard]] auto babysat_cycle_seconds(std::span<const babysat_read> aReads) noexcept -> std::int64_t;

	/// \brief Whether babysat reads may be sent with this much of the rate
	/// limit remaining; none (not read yet) allows them.
	[[nodiscard]] constexpr auto babysat_reads_allowed(const std::optional<std::uint32_t> aRemaining) noexcept -> bool
	{
		return !aRemaining.has_value() || *aRemaining >= babysat_rate_floor;
	}

	/// \brief The better facts a babysat row's next move is decided from: a
	/// failed check that is not required, or that also fails on the base
	/// branch's head, is not a failed check. With requirements unknown every
	/// failed check stays.
	///
	/// \details When that leaves no failed check, a merge state GitHub reports
	/// as unstable only because of them reads as clean. RFC-BPR-0098's table
	/// is unchanged and decides the move from these facts.
	[[nodiscard]] auto babysat_waiting_facts(queue_waiting_facts aFacts, std::span<const babysat_check> aChecks) -> queue_waiting_facts;

	/// \brief The newest log entry I have not seen, for the Home row's
	/// sentence; none when I have seen them all.
	[[nodiscard]] auto babysat_unseen_entry(const babysat_pull_request& aPullRequest) noexcept -> const babysat_log_entry*;

	/// \brief [[BPR-2553]]. Home's queue with each babysat row's next move
	/// decided from `babysat_waiting_facts` (RFC-BPR-0138 AC03), in
	/// `queue_precedes` order. Rows that are not babysat are unchanged.
	[[nodiscard]] auto babysat_queue(std::span<const queue_item> aItems, const babysitting_state& aState) -> std::vector<queue_item>;

	/// \brief [[BPR-2553]]. One queue item as `babysat_queue` gives it.
	[[nodiscard]] auto babysat_item(queue_item aItem, const babysitting_state& aState) -> queue_item;

	/// \brief [[BPR-2553]]. Records the title Home shows for a babysat pull
	/// request; nothing for one that is not babysat or whose title is equal.
	[[nodiscard]] auto title_babysat(babysitting_state aState, const pull_request_ref& aRef, std::string aTitle) -> babysitting_state;

	/// \brief How many failed checks are not required, for the row's sentence.
	[[nodiscard]] auto babysat_optional_failures(std::span<const babysat_check> aChecks) noexcept -> std::size_t;
} // namespace bpr::core

#endif
