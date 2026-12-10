#ifndef BPR_CORE_REVIEWER_REQUEST_HPP
#define BPR_CORE_REVIEWER_REQUEST_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

/// \file
/// \brief [[BPR-1804]]. The reviewer picker in Overview's People section:
/// what it shows, which search answer it keeps, and whether choosing a
/// person asks GitHub for a review.
///
/// \details The owner, 2026-10-28: "Can I add a review from the people
/// section of the overview page? The website gives a nice people search for
/// that". The picker is a small state machine. Every gesture is a pure
/// transition that may name one effect: a search, identified by a number so
/// a late answer to an older query is dropped, or one review request,
/// identified the same way. The host performs effects, debounces typing and
/// cancels; Qt presents the state and keeps the keyboard highlight.
namespace bpr::core {
	/// \brief The longest query sent, in bytes; longer text is cut at a
	/// character boundary. GitHub logins are at most 39 characters.
	inline constexpr std::size_t maximum_reviewer_query_bytes = 64U;
	/// \brief The most people the picker lists.
	inline constexpr std::size_t maximum_reviewer_rows = 30U;

	/// \brief One person GitHub offers as a reviewer.
	struct reviewer_candidate
	{
		/// GitHub's node identity, the one a request names.
		std::string NodeId;
		std::string Login;
		/// The profile name; empty when GitHub has none.
		std::string Name;
		/// GitHub suggests them (they changed or commented on these lines).
		bool Suggested = false;
		/// GitHub says they have commented on the pull request.
		bool Commenter = false;

		auto operator<=>(const reviewer_candidate&) const = default;
	};

	/// \brief What one search answered, as the provider read it.
	struct reviewer_search_answer
	{
		/// The pull request's author; GitHub requests no review from them.
		std::string Author;
		/// GitHub's suggested reviewers, which a query does not filter.
		std::vector<reviewer_candidate> Suggested;
		/// The people who may be asked that match the query, in GitHub's
		/// order.
		std::vector<reviewer_candidate> Matches;
		/// The logins with an open review request.
		std::vector<std::string> Requested;
		/// The logins with a submitted review.
		std::vector<std::string> Reviewed;

		auto operator<=>(const reviewer_search_answer&) const = default;
	};

	/// \brief Where one listed person stands.
	enum class reviewer_standing : std::uint8_t {
		/// No review is requested or in.
		available,
		/// A review request is open.
		requested,
		/// They reviewed. [[BPR-2601]]: choosing them says so and offers a
		/// re-request; only `rerequest_reviewer` asks again.
		reviewed,
	};

	[[nodiscard]] auto name(reviewer_standing aStanding) noexcept -> std::string_view;

	struct reviewer_row
	{
		reviewer_candidate Candidate;
		reviewer_standing  Standing = reviewer_standing::available;

		auto operator<=>(const reviewer_row&) const = default;
	};

	/// \brief The rows a search answer gives for a query: GitHub's
	/// suggestions that match first, then the other matches in GitHub's order,
	/// each login once (logins compare without ASCII case), never the author,
	/// at most `maximum_reviewer_rows`. [[BPR-2601]]. The people already on
	/// the review (requested or reviewed) lead, in that same order, so the
	/// picker shows them before anyone it could add.
	[[nodiscard]] auto reviewer_rows(const reviewer_search_answer& aAnswer, std::string_view aQuery) -> std::vector<reviewer_row>;

	/// \brief The query as it is sent: surrounding spaces and one leading `@`
	/// dropped, cut to `maximum_reviewer_query_bytes` at a character boundary.
	[[nodiscard]] auto normalize_reviewer_query(std::string_view aText) -> std::string;

	/// \brief Why choosing a person asks nothing of GitHub.
	enum class reviewer_choice_refusal : std::uint8_t {
		none,
		/// The picker is closed.
		closed,
		/// A request is already waiting for GitHub's answer.
		busy,
		/// The login is not one the picker lists.
		unknown,
		/// A review request is already open for them.
		already_requested,
		/// [[BPR-1809]]. A removal named someone with no open request.
		not_requested,
		/// [[BPR-2601]]. They reviewed already: a re-request is offered
		/// instead of a plain request.
		already_reviewed,
		/// [[BPR-2601]]. A re-request named someone it was not offered for.
		not_offered,
	};

	[[nodiscard]] auto name(reviewer_choice_refusal aRefusal) noexcept -> std::string_view;

	/// \brief Why a request did not end with the person asked.
	enum class reviewer_request_failure : std::uint8_t {
		/// The connection failed or could not tell what happened.
		connection,
		/// GitHub refused: the viewer may not request reviews here.
		refused,
		/// The pull request changed or is no longer the one in view.
		target_changed,
		/// The request was stopped.
		cancelled,
	};

	[[nodiscard]] auto name(reviewer_request_failure aFailure) noexcept -> std::string_view;

	/// \brief What the picker last has to say about a choice.
	enum class reviewer_notice : std::uint8_t {
		none,
		/// GitHub has the request.
		requested,
		/// GitHub has the request again, after a review.
		rerequested,
		/// GitHub already had a request open; nothing was sent.
		already_requested,
		/// GitHub answered but did not add them: they cannot review here (not
		/// a collaborator with access).
		not_added,
		/// The request failed; `reviewer_request_failure` says how.
		failed,
		/// A request is still waiting for GitHub.
		busy,
		/// [[BPR-1809]]. GitHub has withdrawn the request.
		removed,
		/// [[BPR-1809]]. GitHub had no request open; nothing was sent.
		not_requested,
		/// [[BPR-1809]]. GitHub answered but still lists the request.
		not_removed,
		/// [[BPR-2601]]. They reviewed already; nothing was sent, and a
		/// re-request is offered (`reviewer_picker_state::RerequestOffer`).
		already_reviewed,
	};

	[[nodiscard]] auto name(reviewer_notice aNotice) noexcept -> std::string_view;

	/// \brief The picker as the host keeps it and Qt presents it.
	struct reviewer_picker_state
	{
		bool Open = false;
		/// The normalized query of the latest search asked.
		std::string Query;
		/// The identity of the latest search asked; 0 before any.
		std::uint64_t Search = 0U;
		/// The latest search has not answered.
		bool Searching = false;
		/// The latest search failed.
		std::optional<reviewer_request_failure> SearchFailure;
		/// The latest answer, kept so a later query reorders without asking.
		std::optional<reviewer_search_answer> Answer;
		std::vector<reviewer_row>             Rows;
		/// The identity of the latest request asked; 0 before any.
		std::uint64_t Request = 0U;
		/// The login a request is waiting on.
		std::optional<std::string> Pending;
		/// [[BPR-1809]]. What is waiting is a removal, not a request.
		bool                                    PendingRemoval = false;
		reviewer_notice                         Notice         = reviewer_notice::none;
		std::string                             NoticeLogin;
		std::optional<reviewer_request_failure> NoticeFailure;
		/// [[BPR-1809]]. The notice is about a removal, not a request.
		bool NoticeRemoval = false;
		/// [[BPR-2601]]. The reviewer a re-request is offered for, after
		/// choosing them said they reviewed already. Kept only while the
		/// picker lists them as reviewed and nothing is waiting.
		std::optional<std::string> RerequestOffer;

		auto operator==(const reviewer_picker_state&) const -> bool = default;
	};

	/// \brief Ask for the people matching `Query`.
	struct reviewer_search_effect
	{
		std::uint64_t Search = 0U;
		std::string   Query;

		auto operator<=>(const reviewer_search_effect&) const = default;
	};

	/// \brief Ask GitHub for one review.
	struct reviewer_request_effect
	{
		std::uint64_t Request = 0U;
		std::string   NodeId;
		std::string   Login;
		/// They reviewed already: this asks again.
		bool Rerequest = false;

		auto operator<=>(const reviewer_request_effect&) const = default;
	};

	/// \brief [[BPR-1809]]. Ask GitHub to withdraw one open review request.
	struct reviewer_removal_effect
	{
		std::uint64_t Request = 0U;
		std::string   Login;

		auto operator<=>(const reviewer_removal_effect&) const = default;
	};

	using reviewer_picker_effect = std::variant<std::monostate, reviewer_search_effect, reviewer_request_effect, reviewer_removal_effect>;

	struct reviewer_picker_transition
	{
		reviewer_picker_state  State;
		reviewer_picker_effect Effect;
		/// Set when a choice asked nothing of GitHub.
		reviewer_choice_refusal Refusal = reviewer_choice_refusal::none;
	};

	/// \brief Opens the picker on an empty query and asks for GitHub's
	/// suggestions and the first people. Already open, it asks nothing.
	[[nodiscard]] auto open_reviewer_picker(reviewer_picker_state aState) -> reviewer_picker_transition;

	/// \brief The query changed. A new normalized query is a new search, and
	/// the rows already known are filtered at once; the same one asks nothing.
	[[nodiscard]] auto type_reviewer_query(reviewer_picker_state aState, std::string_view aText) -> reviewer_picker_transition;

	/// \brief A search answered. Only the latest search's answer is kept.
	[[nodiscard]] auto accept_reviewer_search(reviewer_picker_state aState, std::uint64_t aSearch, reviewer_search_answer aAnswer) -> reviewer_picker_state;

	/// \brief A search failed. Only the latest search's failure is shown.
	[[nodiscard]] auto fail_reviewer_search(reviewer_picker_state aState, std::uint64_t aSearch, reviewer_request_failure aFailure) -> reviewer_picker_state;

	/// \brief A person was chosen: one request when they may be asked, or a
	/// refusal in order closed, busy, unknown, already requested, already
	/// reviewed. [[BPR-2601]]. Someone already requested is said to be on
	/// the review and nothing is sent; someone who reviewed is said to have
	/// reviewed and is offered a re-request, nothing sent yet.
	[[nodiscard]] auto choose_reviewer(reviewer_picker_state aState, std::string_view aLogin) -> reviewer_picker_transition;

	/// \brief [[BPR-2601]]. Request re-review was pressed for `aLogin`: one
	/// re-request when the picker offers it for them and they are still listed
	/// as reviewed, or a refusal in order closed, busy, not offered, already
	/// requested.
	[[nodiscard]] auto rerequest_reviewer(reviewer_picker_state aState, std::string_view aLogin) -> reviewer_picker_transition;

	/// \brief [[BPR-1809]]. Remove was pressed on `aLogin`, in People's
	/// roster or on a requested row of the picker; the picker need not be
	/// open. One removal when People (`aShown`, the open requests it shows)
	/// or the picker lists an open request for them, or a refusal in order
	/// busy, not requested. It shares the request identity, so one write is
	/// in flight at a time.
	[[nodiscard]] auto remove_reviewer(reviewer_picker_state aState, std::string_view aLogin, const std::vector<std::string>& aShown) -> reviewer_picker_transition;

	/// \brief What a request's provider answered: the logins GitHub now has
	/// a request open for, and whether a write was sent.
	struct reviewer_request_answer
	{
		std::vector<std::string> Requested;
		bool                     Written = false;

		auto operator<=>(const reviewer_request_answer&) const = default;
	};

	/// \brief A request answered. Only the latest request's answer is kept:
	/// requested (or re-requested) when GitHub lists the login, already
	/// requested when nothing was sent and it does, not added otherwise.
	/// [[BPR-1809]]. A removal's answer: removed when GitHub no longer lists
	/// the login, not requested when nothing was sent and it does not, not
	/// removed otherwise.
	[[nodiscard]] auto finish_reviewer_request(reviewer_picker_state aState, std::uint64_t aRequest, const reviewer_request_answer& aAnswer) -> reviewer_picker_state;

	/// \brief A request failed.
	[[nodiscard]] auto fail_reviewer_request(reviewer_picker_state aState, std::uint64_t aRequest, reviewer_request_failure aFailure) -> reviewer_picker_state;

	/// \brief Closes the picker. A request in flight still finishes, and its
	/// notice is kept for the next opening.
	[[nodiscard]] auto close_reviewer_picker(reviewer_picker_state aState) -> reviewer_picker_state;

	/// \brief The provider's decision just before a write: whether GitHub,
	/// asked first, already has the request open, or the person is the
	/// author, whom GitHub never asks.
	enum class reviewer_write_decision : std::uint8_t {
		write,
		already_requested,
		author,
	};

	[[nodiscard]] auto decide_reviewer_write(const reviewer_search_answer& aObserved, std::string_view aLogin) noexcept -> reviewer_write_decision;

	/// \brief [[BPR-1809]]. The provider's decision just before a removal:
	/// a removal is sent only while GitHub, asked first, lists the request.
	enum class reviewer_removal_decision : std::uint8_t {
		write,
		not_requested,
	};

	[[nodiscard]] auto decide_reviewer_removal(const reviewer_search_answer& aObserved, std::string_view aLogin) noexcept -> reviewer_removal_decision;

	/// \brief [[BPR-1849]]. One review request the viewer asked for: shown
	/// pending until GitHub answers, then kept until a read lists it.
	///
	/// \details The owner, 2026-11-03: "Request a review should immediately
	/// update people." People shows the person at once instead of waiting on
	/// a whole re-read of the pull request; GitHub's answer confirms or
	/// withdraws them, and the next read reconciles, as
	/// `conversation_overlay` does for a resolve.
	struct reviewer_request_change
	{
		/// The picker's request identity (`reviewer_request_effect::Request`).
		std::uint64_t Request = 0U;
		std::string   Login;
		/// [[BPR-1809]]. The viewer withdrew the request: People hides it.
		bool Removal = false;
		/// A removal of a request only this overlay showed (one GitHub
		/// confirmed before any read listed it): if the removal does not
		/// happen, that confirmed request is shown again.
		bool Restores = false;
		/// GitHub answered that the request is open (withdrawn, for a removal).
		bool Confirmed = false;
		/// How many reads since GitHub's answer did not list the person. A
		/// read begun before the request can arrive after it; the second one
		/// that disagrees is believed.
		std::uint8_t Disagreements = 0U;

		auto operator<=>(const reviewer_request_change&) const = default;
	};

	/// \brief The viewer's review requests that reads have not caught up with.
	struct reviewer_request_overlay
	{
		std::vector<reviewer_request_change> Changes;

		auto operator<=>(const reviewer_request_overlay&) const = default;
	};

	/// \brief Records the request a choice asked for, pending. A person
	/// already in the overlay is asked again under the new identity.
	void begin_reviewer_request_change(reviewer_request_overlay& aOverlay, const reviewer_request_effect& aEffect);

	/// \brief [[BPR-1809]]. Records the removal a Remove asked for, pending.
	/// A change already held for the person is replaced.
	void begin_reviewer_removal_change(reviewer_request_overlay& aOverlay, const reviewer_removal_effect& aEffect);

	/// \brief GitHub answered request `aRequest`: confirmed when the answer
	/// lists the person, withdrawn otherwise (GitHub did not add them). An
	/// answer to a request the overlay does not hold changes nothing.
	/// [[BPR-1809]]. A removal is confirmed when the answer does not list
	/// the person, and withdrawn when it still does.
	void settle_reviewer_request_change(reviewer_request_overlay& aOverlay, std::uint64_t aRequest, const reviewer_request_answer& aAnswer);

	/// \brief The request failed or went unanswered: People shows the read again.
	void abandon_reviewer_request_change(reviewer_request_overlay& aOverlay, std::uint64_t aRequest);

	/// \brief A new read arrived listing `aRequested`, the logins with an
	/// open review request. A confirmed change it lists is done; one it does
	/// not list a second time is given up. Pending changes stay.
	/// [[BPR-1809]]. For a removal the other way round: done when the read
	/// does not list the person, given up the second time it does.
	void observe_reviewer_requests(reviewer_request_overlay& aOverlay, const std::vector<std::string>& aRequested);

	/// \brief One person People shows as requested that the read does not list.
	struct projected_reviewer_request
	{
		std::string Login;
		/// GitHub has not answered yet.
		bool Pending = false;
		/// [[BPR-1809]]. The viewer withdrew this request, which the read
		/// still lists: People marks it removing while `Pending`, and leaves
		/// it out once GitHub has answered.
		bool Removed = false;

		auto operator<=>(const projected_reviewer_request&) const = default;
	};

	/// \brief The requests People adds to the read's `aRequested`: each
	/// change whose person the read does not list, in the order asked.
	/// [[BPR-1809]]. Then each removal whose person the read still lists,
	/// `Removed`, in the order asked.
	[[nodiscard]] auto project_reviewer_requests(const std::vector<std::string>& aRequested, const reviewer_request_overlay& aOverlay)
		-> std::vector<projected_reviewer_request>;
} // namespace bpr::core

#endif
