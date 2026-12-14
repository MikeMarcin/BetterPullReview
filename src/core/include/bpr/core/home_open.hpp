#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_HOME_OPEN_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_HOME_OPEN_HPP

/// \file
/// \brief [[BPR-1357]]. What Home shows of a pull request it was asked to open.
///
/// \details The owner, 2026-10-09: "There's no obvious immediate indication you
/// actually tried to open a review if there is real network latency on the
/// action." A first read stays on Home until GitHub answers ([[BPR-1200]]), so
/// with a slow network a click on a row changed nothing the reviewer could see.
///
/// This is the decision behind what Home shows instead. It follows one read by
/// the request identity the GitHub transition gave it: opening from the gesture
/// on, waiting once the application's clock says the read has taken longer than
/// `home_open_wait_milliseconds`, and failed with its reason. A loaded or
/// cancelled read leaves nothing to show. Every observation names its request,
/// so a late one for another read changes nothing.

#include "bpr/core/github_model.hpp"

#include <compare>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace bpr::core {
	/// \brief How long a read may take before Home says which step it is on and
	/// offers Cancel. The application measures it; the core only names it.
	inline constexpr std::uint32_t home_open_wait_milliseconds = 800U;

	/// \brief Where a pull request Home asked for stands.
	enum class home_open_phase : std::uint8_t {
		/// Requested; said at once on the control that asked.
		opening,
		/// Still unanswered after the wait: the step it is on, and Cancel.
		waiting,
		/// The read failed: the reason, and Retry where it can help.
		failed,
	};

	/// \brief One pull request Home asked for, by its read's request identity.
	struct home_open_state
	{
		request_id          Request;
		repository_locator  Repository;
		pull_request_number Number;
		home_open_phase     Phase  = home_open_phase::opening;
		github_reason_code  Reason = github_reason_code::none;

		auto operator<=>(const home_open_state&) const = default;
	};

	/// \brief The application's clock: the wait for one read has passed.
	struct home_open_waited
	{
		request_id Request;

		auto operator<=>(const home_open_waited&) const = default;
	};

	/// \brief Applies one GitHub transition's read to what Home shows.
	///
	/// \details A first read's pending stage starts a new opening and replaces
	/// whatever was shown. Its loaded or cancelled stage ends it; its failed
	/// stage keeps it as a failure. A refresh is not an opening and changes
	/// nothing, and a stage for another request changes nothing.
	[[nodiscard]] auto apply_home_open(
		const std::optional<home_open_state>& aState,
		const github_transition_output&       aTransition) -> std::optional<home_open_state>;

	/// \brief Applies the application's wait: an opening of that same request
	/// becomes waiting; anything else is unchanged.
	[[nodiscard]] auto apply_home_open(
		const std::optional<home_open_state>& aState,
		const home_open_waited&               aWaited) -> std::optional<home_open_state>;

	/// \brief Keeps what Home shows true to the read lane it follows.
	///
	/// \details A lane can drop its pending read without a transition of its
	/// own: a retired session resets it. An opening or a waiting whose request
	/// is no longer the lane's pending read ends; a failure is kept.
	[[nodiscard]] auto reconcile_home_open(
		const std::optional<home_open_state>& aState,
		const github_state&                   aLane) -> std::optional<home_open_state>;

	/// \brief Whether Cancel is offered: only while waiting, so the first
	/// moments of an ordinary open stay quiet.
	[[nodiscard]] auto home_open_cancellable(const std::optional<home_open_state>& aState) noexcept -> bool;

	/// \brief Whether a cancel naming `aRequest` is for the read Home shows,
	/// and that read is still the lane's pending one.
	[[nodiscard]] auto admit_home_open_cancel(
		const std::optional<home_open_state>& aState,
		const github_state&                   aLane,
		request_id                            aRequest) noexcept -> bool;

	/// \brief Whether Retry is offered for a failure: not when the name itself
	/// was refused, since asking again cannot change that answer.
	[[nodiscard]] auto home_open_retryable(const std::optional<home_open_state>& aState) noexcept -> bool;

	/// \brief Whether a gesture naming this pull request is the one already
	/// being opened, so a second click or Return asks for nothing.
	[[nodiscard]] auto home_open_in_flight(
		const std::optional<home_open_state>& aState,
		const repository_locator&             aRepository,
		pull_request_number                   aNumber) noexcept -> bool;

	/// \brief [[BPR-2216]]. The pull request a Home row named when it was
	/// asked for: the queue's row or a Recently viewed row, so a pull request
	/// this account has read before.
	struct home_open_listed
	{
		repository_locator  Repository;
		pull_request_number Number;

		auto operator<=>(const home_open_listed&) const = default;
	};

	/// \brief [[BPR-2216]]. What the window knows of an opening besides its
	/// read's stage.
	struct home_open_facts
	{
		/// The Home row the open was asked from, if any.
		std::optional<home_open_listed> Listed;
		/// GitHub has answered enough of the read, or shown its overview, to
		/// say this connection can read it ([[BPR-1200]]).
		bool Answered = false;

		auto operator<=>(const home_open_facts&) const = default;
	};

	/// \brief [[BPR-2216]]. What a pull request being opened is to its window
	/// while the first read runs.
	struct home_open_presence
	{
		/// The window shows the pull request's page, loading, rather than Home.
		bool Page = false;
		/// It is the window's active pull request: Home's Active review card
		/// names it, its queue row is marked, and Home's button returns to it.
		bool Active = false;

		auto operator<=>(const home_open_presence&) const = default;
	};

	/// \brief [[BPR-2216]]. Decides what an opening is to the window from the
	/// request on, not from the read's end.
	///
	/// \details The owner, 2026-11-16: "The pull request window doesn't open
	/// very quickly. If I click home from a pull request that's not finished
	/// loading it doesn't change it to the return button and it doesn't have
	/// the active pull request near the top of home." A read in flight (opening
	/// or waiting) that a Home row named shows its page at once and is the
	/// window's active pull request: that account has read it, so the empty
	/// page [[BPR-1200]] keeps from a refused name cannot follow. A name with
	/// no row, typed into Home's bar, still waits on Home for GitHub's first
	/// answers and becomes active once they have come. A failed read, or none,
	/// is neither.
	[[nodiscard]] auto decide_home_open_presence(
		const std::optional<home_open_state>& aState,
		const home_open_facts&                aFacts) noexcept -> home_open_presence;

	/// \brief [[BPR-2609]]. What a Home gesture naming one pull request does.
	enum class home_reopen : std::uint8_t {
		/// Another pull request: the ordinary open, which reads it.
		read,
		/// The pull request already being opened: its page, asking nothing again.
		opening,
		/// The review this window shows: back to it as it was, reading nothing.
		shown,
		/// As `shown`, and Home's row has observed a head the shown read has
		/// not: the window says so, and Refresh reads it. Nothing is read.
		shown_moved,
	};

	/// \brief [[BPR-2609]]. What the window knows when a Home row is opened.
	struct home_reopen_facts
	{
		/// The pull request the row names.
		repository_locator  Repository;
		pull_request_number Number;
		/// The row names exactly the review this window shows, loaded, behind
		/// Home or in front: a queue row by its exact host, account,
		/// repository and number; a Recently viewed row by the application's
		/// mark of the entry this window is reading.
		bool Shown = false;
		/// The head the shown read holds; empty when unknown.
		std::string ShownHead;
		/// The head Home's row last observed; empty when unknown, as on a
		/// Recently viewed row.
		std::string RowHead;

		auto operator<=>(const home_reopen_facts&) const = default;
	};

	/// \brief [[BPR-2609]]. Decides whether a Home gesture reads the pull
	/// request or goes back to the one this window already has.
	///
	/// \details The owner, 2026-12-11: "Can we make it so that if you open a
	/// PR on home that is already opened in that window it just goes back to
	/// it instead of reloading it from scratch". Opening the review this
	/// window shows returns to it with its modality, file, scroll, selection
	/// and drafts, and reads nothing; this replaces [[BPR-1475]]'s read per
	/// reopen for Home's rows. A head Home has seen move is said, not read:
	/// Refresh takes it in place. The pull request already being opened is
	/// [[BPR-1357]]'s: nothing is asked again. Anything else reads.
	[[nodiscard]] auto decide_home_reopen(
		const std::optional<home_open_state>& aState,
		const home_reopen_facts&              aFacts) noexcept -> home_reopen;

	/// \brief [[BPR-1679]]. Whether Home's own loading gives way to the reads
	/// the profile's windows are waiting for.
	///
	/// \details The owner, 2026-10-20: "When I'm on the home and it's still
	/// loading prs, if i double click to open a PR, even though its greyed out,
	/// it should give that action priority." Every GitHub read of a profile
	/// runs on one lane, so a pull request asked for while Home's discovery is
	/// reading waited behind it. Discovery gives way while any of \p aLanes has
	/// a pull request read pending, the first read of an open and a reread
	/// alike, and resumes once none has.
	///
	/// [[BPR-1680]]. When \p aDiscoveryBeside, discovery reads on lanes of its
	/// own and the window reads keep theirs, so a read asked for never waits
	/// behind it: Home's loading does not give way, and keeps loading while the
	/// pull request opens.
	[[nodiscard]] auto home_loading_yields(std::span<const github_state> aLanes, bool aDiscoveryBeside = false) noexcept -> bool;

	/// \brief [[BPR-1848]]. What Home's discovery reads when the reviewer comes
	/// back to Home from a pull request.
	enum class home_return_read : std::uint8_t {
		/// Nothing: no account, a rate limit holds discovery off, or the list
		/// is fresh and the pull request left is not on it.
		nothing,
		/// The list is fresh: only the pull request left, so its row says what
		/// the reviewer just did there.
		left,
		/// The list has aged past the freshness window: the whole refresh,
		/// with the pull request left read first when it is listed.
		everything,
		/// A refresh is running: the pull request left is read next, ahead
		/// of what that refresh still has queued.
		left_next,
	};

	/// \brief [[BPR-1848]]. What discovery knows when the reviewer comes back.
	struct home_return_facts
	{
		/// An account session is adopted.
		bool Session = false;
		/// A refresh, of the whole list or of one row, is running.
		bool Running = false;
		/// A rate limit holds discovery off.
		bool BackingOff = false;
		/// Seconds since the last refresh that ran to its end; none if none has.
		std::optional<std::int64_t> SinceLastEnded;
		/// How long a refreshed list stays fresh.
		std::int64_t FreshnessSeconds = 0;
		/// The pull request left is on this account's Home.
		bool LeftListed = false;

		auto operator<=>(const home_return_facts&) const = default;
	};

	/// \brief [[BPR-1848]]. Decides what coming back to Home reads.
	///
	/// \details The owner, 2026-11-03: "I hate how slow the home refresh is
	/// every time I finish with a PR and return there." Home is shown from what
	/// it already lists at once; this only decides what is read behind it. A
	/// fresh list reads only the row the reviewer has just left, one read in
	/// place of the whole refresh; an aged list is refreshed as activation
	/// always refreshed it, starting from that row.
	[[nodiscard]] auto decide_home_return(const home_return_facts& aFacts) noexcept -> home_return_read;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_HOME_OPEN_HPP
