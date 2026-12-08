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

	/// \brief What the owner chose for one babysat pull request
	/// (Babysitting options…); new ones take the profile's defaults.
	struct babysat_options
	{
		bool         RaiseReady        = true;
		bool         RaiseStillWaiting = true;
		std::int64_t WaitSeconds       = babysat_default_wait_seconds;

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

	/// \brief A condition that held at the last read, so it is not reported
	/// twice. `Subject` is a check name, or empty.
	struct babysat_condition
	{
		babysat_reason Reason = babysat_reason::failing;
		std::string    Subject;

		auto operator<=>(const babysat_condition&) const = default;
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

		auto operator<=>(const babysat_step&) const = default;
	};

	/// \brief RFC-BPR-0138's quiet-or-raise table.
	///
	/// \details Deterministic: the same memory, observation and options give
	/// the same step. `aObservation.At` is the only time read, and only for
	/// rounds, the wait and the unreadable stretch.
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

	/// \brief One babysat pull request of the profile.
	struct babysat_pull_request
	{
		pull_request_ref Ref;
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

		auto operator<=>(const babysitting_state&) const = default;
	};

	/// \brief Whether babysitting is on for one pull request (started and not
	/// ended).
	[[nodiscard]] auto babysat(const babysitting_state& aState, const pull_request_ref& aRef) noexcept -> bool;

	/// \brief How many pull requests are babysat.
	[[nodiscard]] auto babysat_count(const babysitting_state& aState) noexcept -> std::size_t;

	/// \brief Why Babysit was refused.
	enum class babysit_refusal : std::uint8_t {
		/// Only open pull requests the account authored are babysat.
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
	/// authored, or refuses with the reason. A pull request whose earlier
	/// babysitting ended starts again with a new log.
	[[nodiscard]] auto start_babysitting(babysitting_state aState, const pull_request_ref& aRef, bool aAuthored, bool aOpen, const babysat_options& aOptions, std::int64_t aNow) -> babysit_start;

	/// \brief Stop babysitting: ends it now and keeps its log for the
	/// retention period. Nothing for a pull request that is not babysat.
	[[nodiscard]] auto stop_babysitting(babysitting_state aState, const pull_request_ref& aRef, std::int64_t aNow) -> babysitting_state;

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
	};

	/// \brief Decides one observation for a babysat pull request and records
	/// it: memory, log entries and the end. Nothing for one that is not
	/// babysat, and nothing while babysitting is paused.
	[[nodiscard]] auto apply_babysat_observation(babysitting_state aState, const pull_request_ref& aRef, const babysat_observation& aObservation) -> babysat_applied;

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
