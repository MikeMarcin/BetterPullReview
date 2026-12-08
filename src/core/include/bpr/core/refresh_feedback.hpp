#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_REFRESH_FEEDBACK_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_REFRESH_FEEDBACK_HPP

/// \file
/// \brief [[BPR-1575]]. What a refresh says while it runs and once it ends.
///
/// \details The owner, 2026-10-17: "I wish that refresh on both Home and PR
/// was more visible as an action. It's kind of hard to tell it's doing
/// anything."
///
/// Both refreshes, the open pull request's and Home's discovery, follow the
/// same lifecycle: started by the reviewer or by the application itself,
/// under way, then updated (with what changed, or nothing) or failed (offline,
/// rate limited, or another reason, with how long GitHub asked to wait). This
/// decides that lifecycle from the real read's own stages, what the update
/// changed from the two accepted observations either side of it, how old the
/// last update is in the words the reviewer reads, and what is announced. The
/// presenter supplies the clock readings; nothing here reads a clock.

#include "bpr/core/github_model.hpp"
#include "bpr/core/review_queue.hpp"

#include <array>
#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace bpr::core {
	/// \brief Who asked for a refresh.
	enum class refresh_trigger : std::uint8_t {
		/// The reviewer's Refresh: the button, its shortcut or its menu item.
		reviewer,
		/// The application, by itself: after publishing, after resolving a
		/// thread, or arriving at Home with a list that is out of date.
		automatic,
		/// Another window of the profile read the same thing; this window was
		/// handed its answer.
		elsewhere,
	};

	/// \brief Why a refresh failed, as the reviewer can act on it.
	enum class refresh_failure : std::uint8_t {
		/// GitHub could not be reached: the network, a timeout.
		offline,
		/// GitHub's rate limit, primary or secondary.
		rate_limited,
		/// The account is no longer signed in or allowed.
		signed_out,
		/// Anything else.
		other,
	};

	/// \brief Classifies a GitHub reason into what the reviewer can do about it.
	[[nodiscard]] auto refresh_failure_of(github_reason_code aReason) noexcept -> refresh_failure;

	/// \brief The pull request's state, as a refresh compares it.
	enum class refresh_status : std::uint8_t {
		open,
		draft,
		closed,
		merged,
	};

	/// \brief What one accepted read of a pull request held, as far as a
	/// refresh reports changes in it.
	struct pull_request_refresh_observation
	{
		/// Identities of the comments and replies, threads' and the pull
		/// request's own, in any order.
		std::vector<std::string> Comments{ };
		/// Identities of the submitted reviews, in any order.
		std::vector<std::string> Reviews{ };
		/// The head commit's identity.
		std::string    Head{ };
		std::uint64_t  Commits = 0U;
		refresh_status Status  = refresh_status::open;

		auto operator<=>(const pull_request_refresh_observation&) const = default;
	};

	/// \brief What one refresh brought that the reviewer had not seen.
	struct refresh_changes
	{
		std::uint32_t NewComments = 0U;
		std::uint32_t NewReviews  = 0U;
		/// The head moved: someone pushed.
		bool          NewPush    = false;
		std::uint32_t NewCommits = 0U;
		/// The state the pull request moved to, if it moved.
		std::optional<refresh_status> Status{ };
		/// [[BPR-0990]]. Home: pull requests discovery listed that it had not.
		std::uint32_t NewPullRequests = 0U;

		auto operator<=>(const refresh_changes&) const = default;
	};

	/// \brief Whether the refresh brought anything at all.
	[[nodiscard]] auto any(const refresh_changes& aChanges) noexcept -> bool;

	/// \brief What changed between two accepted reads of one pull request.
	/// \details Counts only what is new: a comment deleted since is not news,
	/// and an identity that was already there is not new however it changed.
	/// A head that moved is one push whatever it carried; the commit count's
	/// growth is said beside it.
	[[nodiscard]] auto compare_refresh(const pull_request_refresh_observation& aBefore,
									   const pull_request_refresh_observation& aAfter) -> refresh_changes;

	/// \brief [[BPR-0990]]. What Home's discovery found that it had not listed.
	[[nodiscard]] auto compare_refresh(const std::vector<pull_request_ref>& aBefore,
									   const std::vector<pull_request_ref>& aAfter) -> refresh_changes;

	/// \brief Where a refresh stands.
	enum class refresh_phase : std::uint8_t {
		/// Nothing has been refreshed in this window yet.
		never,
		/// A read is under way.
		refreshing,
		/// The last refresh answered.
		updated,
		/// The last refresh failed; what was shown is kept.
		failed,
	};

	/// \brief One surface's refresh, in the facts its presentation needs.
	struct refresh_state
	{
		refresh_phase   Phase   = refresh_phase::never;
		refresh_trigger Trigger = refresh_trigger::reviewer;
		/// What the last update brought; empty after a failure.
		refresh_changes Changes{ };
		refresh_failure Failure = refresh_failure::other;
		/// How long GitHub asked to wait, when it did.
		std::optional<std::uint32_t> RetryAfterSeconds{ };
		/// When the content shown was last brought up to date, in the
		/// application clock's seconds. Kept through later refreshes and failures.
		std::optional<std::int64_t> UpdatedAt{ };
		/// When the last refresh ended, either way.
		std::optional<std::int64_t> SettledAt{ };

		auto operator<=>(const refresh_state&) const = default;
	};

	/// \brief A read began.
	struct refresh_started
	{
		refresh_trigger Trigger = refresh_trigger::reviewer;

		auto operator<=>(const refresh_started&) const = default;
	};

	/// \brief A read was accepted.
	struct refresh_succeeded
	{
		refresh_changes Changes{ };
		std::int64_t    At = 0;

		auto operator<=>(const refresh_succeeded&) const = default;
	};

	/// \brief A read failed.
	struct refresh_failed
	{
		refresh_failure              Failure = refresh_failure::other;
		std::optional<std::uint32_t> RetryAfterSeconds{ };
		std::int64_t                 At = 0;

		auto operator<=>(const refresh_failed&) const = default;
	};

	/// \brief A read stopped before it answered, as by closing what it read.
	struct refresh_cancelled
	{
		auto operator<=>(const refresh_cancelled&) const = default;
	};

	using refresh_event = std::variant<refresh_started, refresh_succeeded, refresh_failed, refresh_cancelled>;

	/// \brief Applies one event of the read to a surface's refresh.
	/// \details A start while a read is already under way keeps it, and the
	/// reviewer's own gesture outranks one the application made, so pressing
	/// Refresh during an automatic update makes it the reviewer's. A success
	/// or failure ends the read. A cancel returns to what was settled before.
	/// An end with no read under way still records its outcome: an answer
	/// handed over by another window arrives that way.
	[[nodiscard]] auto apply_refresh(const refresh_state& aState, const refresh_event& aEvent) -> refresh_state;

	/// \brief How long ago the last update was, in the words' units.
	enum class refresh_age_unit : std::uint8_t {
		just_now,
		minutes,
		hours,
		days,
	};

	struct refresh_age
	{
		refresh_age_unit Unit  = refresh_age_unit::just_now;
		std::uint32_t    Count = 0U;

		auto operator<=>(const refresh_age&) const = default;
	};

	/// \brief The age of an update at `aNow`: just now under a minute (or for a
	/// clock that went back), then whole minutes, hours and days, rounded down.
	[[nodiscard]] auto refresh_age_at(std::int64_t aUpdatedAt, std::int64_t aNow) noexcept -> refresh_age;

	/// \brief Seconds from `aNow` until `refresh_age_at` would give other words,
	/// so a presenter can wake exactly then rather than polling.
	[[nodiscard]] auto refresh_age_next_change_seconds(std::int64_t aUpdatedAt, std::int64_t aNow) noexcept -> std::int64_t;

	/// \brief What a change in the refresh says to a screen reader, at most once.
	enum class refresh_announcement : std::uint8_t {
		none,
		/// "Refreshing": the reviewer's own gesture only. An update the
		/// application makes by itself is not announced until it brings news.
		started,
		/// "Updated: 2 new comments" or "Nothing new".
		updated,
		/// Why it failed and what can be done.
		failed,
	};

	/// \brief The announcement between two states of one surface's refresh.
	/// \details The reviewer's refresh is announced when it starts and when it
	/// ends either way. An automatic or handed-over one is announced only when
	/// it brought something or failed, so the application talking to itself
	/// never interrupts a reader.
	[[nodiscard]] auto refresh_announcement_between(const refresh_state& aBefore, const refresh_state& aAfter) noexcept
		-> refresh_announcement;

	/// \brief [[BPR-2315]]. Whether a read under way stays out of the reader's way.
	/// \details The owner, 2026-11-20: "I just get the feeling like my PRs dim
	/// while I'm reading them quite often", and of the reread on coming back:
	/// "after 5 minutes usually nothing has changed so its just disruptive for
	/// no value for it to dim like that". A read the application makes by
	/// itself, or one another window made, is quiet while it runs: what the
	/// reviewer reads is not veiled, the status line keeps its words, and the
	/// Refresh button neither turns nor says it is busy; the content is updated
	/// in place when the read lands. Only the reviewer's own Refresh shows its
	/// wait (a first load is not a refresh and keeps its own loading look).
	/// Pressing Refresh during a quiet read makes it the reviewer's, and from
	/// then on it shows.
	[[nodiscard]] auto refresh_quiet(const refresh_state& aState) noexcept -> bool;

	/// \brief [[BPR-2315]]. Whether a read that just ended leaves its settled
	/// cue: the tick on Refresh and the note saying what it brought.
	/// \details The reviewer's own refresh always does, saying nothing new when
	/// it found nothing. A quiet one does only when it brought something, so a
	/// reread that found nothing changes nothing on screen. A failure is not a
	/// settled cue: it is always said.
	[[nodiscard]] auto refresh_settled_cue(const refresh_state& aBefore, const refresh_state& aAfter) noexcept -> bool;

	/// \brief [[BPR-2315]]. Why the open pull request is read again, as the
	/// diagnostic log names it, so a reread the reviewer noticed can be matched
	/// with what asked for it.
	enum class refresh_cause : std::uint8_t {
		/// The reviewer's Refresh: the button, its shortcut, its menu item or Retry.
		reviewer,
		/// [[BPR-1850]]. The notification poll reported activity on it.
		activity,
		/// [[BPR-1867]]. The window came back to it after its update aged.
		return_to_window,
		/// The reviewer published a review, a reply or a resolution.
		publication,
		/// The reviewer saved an edit to the description or a comment.
		edit,
	};

	/// \brief The logged names of each cause, in order.
	inline constexpr std::array<std::string_view, 5> refresh_cause_names{ "reviewer", "activity", "return", "publication", "edit" };
	/// \brief A pull request read's started line names its cause as exactly
	/// `refresh_cause=NAME`.
	inline constexpr std::string_view refresh_cause_detail_prefix = "refresh_cause=";

	[[nodiscard]] auto name(refresh_cause aCause) noexcept -> std::string_view;
	/// \brief The cause a started line's detail names, when it is exactly
	/// `refresh_cause=NAME` for a known cause.
	[[nodiscard]] auto parse_refresh_cause_detail(std::string_view aDetail) noexcept -> std::optional<refresh_cause>;

	/// \brief [[BPR-1867]]. How long the open pull request stays current for a
	/// window that comes back to it: Home's discovery keeps the same five minutes.
	inline constexpr std::int64_t refresh_return_seconds = 300;
	/// \brief How long a rate limit is waited out when GitHub named no wait.
	inline constexpr std::uint32_t refresh_rate_wait_seconds = 60U;

	/// \brief [[BPR-1867]]. Whether a window coming back to the pull request it
	/// shows reads it again by itself.
	/// \details Only an update older than `refresh_return_seconds` is read
	/// again, the first read's as any refresh's; nothing while a read runs or
	/// before anything was read, and nothing
	/// while a rate limit's wait lasts. This is the open pull request's only
	/// news for a sign-in GitHub refuses the notification list, and catches
	/// what the list does not carry (a push, a thread I take no part in).
	[[nodiscard]] auto refresh_due_on_return(const refresh_state& aState, std::int64_t aNow) noexcept -> bool;

	/// \brief [[BPR-1867]]. What a window owes its open pull request.
	struct reread_facts
	{
		/// A reread is owed.
		bool Owed = false;
		/// Only the application's own news owes it (activity on GitHub, a
		/// return): it may wait while the reviewer writes. A publication's
		/// reread does not.
		bool Quiet = false;
		/// A read is running: it may predate the news, so the reread follows it.
		bool Reading = false;
		/// The reviewer is writing in one of the window's multi-line editors.
		bool Composing = false;

		auto operator<=>(const reread_facts&) const = default;
	};

	enum class reread_step : std::uint8_t {
		/// Nothing is owed.
		none,
		/// Owed, but not now: asked again when the read settles or the
		/// reviewer stops writing.
		wait,
		/// Read the pull request again now.
		now,
	};

	/// \brief [[BPR-1867]]. Whether the owed reread runs now.
	[[nodiscard]] auto decide_reread(const reread_facts& aFacts) noexcept -> reread_step;

	/// \brief [[BPR-2316]]. One review thread as the freshness stamp sees it.
	struct freshness_thread
	{
		std::string   Thread{ };
		bool          Resolved = false;
		std::uint32_t Comments = 0U;

		auto operator<=>(const freshness_thread&) const = default;
	};

	/// \brief [[BPR-2316]]. One check run or commit status on the head, as the
	/// freshness stamp sees it: its identity (a check run's node, or
	/// `status:` and a status's node) and its state (a check run's status and
	/// conclusion; a status never changes, so it has none).
	struct freshness_check
	{
		std::string Check{ };
		std::string State{ };

		auto operator<=>(const freshness_check&) const = default;
	};

	/// \brief [[BPR-2316]]. What says whether a pull request changed: either
	/// what the accepted read showed, or what the cheap probe answered.
	/// \details The owner, 2026-11-20, of the reread on coming back: "if
	/// something did change after the cheap anything new then im fine with
	/// dimming". GitHub's `updatedAt` moves with a push, a comment, a review,
	/// a reply, an edit of the title or description, a label and the state.
	/// It does not move when a check finishes or a thread is resolved, so the
	/// head's checks and the threads are compared one by one. A collection
	/// either side did not observe is left out of the comparison.
	struct pull_request_stamp
	{
		/// GitHub's own last update, exactly as it spelled it.
		std::optional<std::string> UpdatedAt{ };
		std::string                Head{ };
		/// `open`, `draft`, `closed` or `merged`.
		std::string State{ };
		/// How many review threads there are, and some or all of them (the
		/// probe reads the first hundred); absent when not observed.
		std::optional<std::uint32_t>                 ThreadTotal{ };
		std::optional<std::vector<freshness_thread>> Threads{ };
		/// The head's check runs and its commit statuses (the probe reads
		/// the first hundred of both together); each absent when not observed.
		std::optional<std::vector<freshness_check>> CheckRuns{ };
		std::optional<std::vector<freshness_check>> Statuses{ };

		auto operator<=>(const pull_request_stamp&) const = default;
	};

	/// \brief [[BPR-2316]]. What the freshness probe answered.
	enum class freshness_answer : std::uint8_t {
		/// Nothing it covers changed: the pull request is not read again.
		unchanged,
		/// Something changed: the pull request is read again, as before.
		changed,
		/// The probe failed, was refused or could not be compared: the pull
		/// request is read again, as before.
		unknown,
	};

	/// \brief The logged names of each answer, in order.
	inline constexpr std::array<std::string_view, 3> freshness_answer_names{ "unchanged", "changed", "unknown" };
	/// \brief A probe's diagnostic line names its answer as exactly
	/// `freshness_probe=NAME`.
	inline constexpr std::string_view freshness_detail_prefix = "freshness_probe=";

	[[nodiscard]] auto name(freshness_answer aAnswer) noexcept -> std::string_view;
	/// \brief The answer a probe line's detail names, when it is exactly
	/// `freshness_probe=NAME` for a known answer.
	[[nodiscard]] auto parse_freshness_detail(std::string_view aDetail) noexcept -> std::optional<freshness_answer>;

	/// \brief [[BPR-2316]]. Whether the pull request changed since it was shown.
	/// \details No answer is `unknown`. Otherwise `changed` when the update
	/// time, the head or the state differ; when both sides observed the
	/// threads and their count differs, or a probed thread is not shown or
	/// differs in resolution or replies; when both sides observed the check
	/// runs (or the statuses) and a probed one is not shown or differs in its
	/// state. Anything else is `unchanged`.
	[[nodiscard]] auto compare_freshness(const pull_request_stamp& aShown, const std::optional<pull_request_stamp>& aProbed) -> freshness_answer;

	/// \brief [[BPR-2316]]. The shown pull request is current at `aAt`: the
	/// probe found nothing new, so the update's age starts again and nothing
	/// else about the refresh changes. Ignored while a read runs or before
	/// anything was read.
	[[nodiscard]] auto confirm_refresh(const refresh_state& aState, std::int64_t aAt) noexcept -> refresh_state;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_REFRESH_FEEDBACK_HPP
