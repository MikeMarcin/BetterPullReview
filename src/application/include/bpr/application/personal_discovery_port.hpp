#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_PERSONAL_DISCOVERY_PORT_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_PERSONAL_DISCOVERY_PORT_HPP

#include "bpr/core/discovery_diagnosis.hpp"

#include "bpr/application/github_provider_port.hpp"
#include "bpr/core/review_queue_attention.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace bpr::application {
	/// \brief [[BPR-0988]]. Why a saved repository is searched for the viewer.
	enum class personal_discovery_reason : std::uint8_t {
		/// Open pull requests the viewer authored.
		authored,
		/// Open pull requests that ask the viewer, by name, for a review.
		requested,
		/// Metadata and submitted reviews of one already enrolled pull request.
		retained,
		/// Open pull requests assigned to the viewer that someone else (a
		/// bot, say) authored; the viewer's own are `authored`'s.
		assigned,
	};

	/// \brief The largest page one discovery search reads: a longer answer is
	/// partial, never exhausted.
	inline constexpr std::size_t maximum_personal_discovery_rows = 100U;
	/// \brief The requested-reviewers reads one discovery answer may issue.
	inline constexpr std::size_t maximum_personal_discovery_details = 30U;
	/// \brief Retained pull requests refreshed per cycle, with at most four review pages each.
	inline constexpr std::size_t maximum_personal_discovery_retained = 30U;
	inline constexpr std::size_t maximum_personal_discovery_reviews  = 400U;

	/// \brief [[BPR-1680]]. A pull request this refresh's retained read
	/// already read in full, which a search need not read again.
	struct personal_discovery_known
	{
		core::repository_locator  Repository;
		core::pull_request_number Number;

		auto operator<=>(const personal_discovery_known&) const = default;
	};

	/// \brief One bounded personal search or retained pull request metadata read.
	///
	/// \details The exact accepted authority a pull request read carries, the
	/// viewer whose login is searched for, and the repository context that
	/// scopes every request. A retained read names one already enrolled pull
	/// request; no snapshot or diff is requested.
	struct personal_discovery_request
	{
		core::repository_request_context            Context;
		github_profile_authority                    ProfileAuthority;
		github_viewer_record                        Viewer;
		github_capability_cache_entry               CapabilityEvidence;
		github_account_transport                    AccountTransport;
		personal_discovery_reason                   Reason = personal_discovery_reason::authored;
		std::optional<core::application_session_id> AuthenticationSession;
		/// Present only for a retained read; never a discovery search qualifier.
		std::optional<core::pull_request_number> Number;
		std::uint64_t                            FactRevision = 0;
		/// [[BPR-1680]]. A search only: the pull requests, in repository and
		/// number order, this refresh already read in full. A found row for
		/// one of them comes back `Reused`, without its own detail reads.
		std::vector<personal_discovery_known> Known;
		/// [[BPR-1680]]. A search only: every saved repository the one search
		/// names, in order, starting with the context's; empty means the
		/// context's repository alone. Each row says which it belongs to.
		std::vector<core::repository_locator> Repositories;
		/// [[BPR-1680]]. A retained read of several pull requests of the
		/// context's repository: all of them, ascending, `Number` the first;
		/// empty for `Number` alone. The answer has one row for each pull
		/// request it could read; one it could not is left out.
		std::vector<core::pull_request_number> Numbers;
		/// [[RFC-BPR-0098]]. A batched retained read only: those of `Numbers`
		/// the viewer authored, ascending, whose conversations awaiting a
		/// reply are read too. A batch of one names exactly one.
		std::vector<core::pull_request_number> Authored;

		auto operator<=>(const personal_discovery_request&) const = default;
	};

	/// \brief Submitted-review evidence without a review's prose or conversation.
	struct personal_discovery_review
	{
		std::uint64_t                  DatabaseId = 0U;
		std::optional<github_actor_id> Author;
		github_review_state            State = github_review_state::uninitialized;
		std::optional<commit_oid>      Commit;
		/// [[BPR-1718]]. When it was submitted, in seconds since the epoch
		/// (UTC); none for a pending review or one whose time was not read.
		std::optional<std::int64_t> SubmittedAt;
		/// [[RFC-BPR-0098]]. The author's login, for naming who reviewed;
		/// empty for a deleted account.
		std::string Login;

		auto operator<=>(const personal_discovery_review&) const = default;
	};

	/// \brief One pull request a discovery read found, with what it established.
	///
	/// \details `Detailed` says the pull request's requested reviewers were
	/// read. For an authored row it gives `ReviewersAwaited`; a requested row is
	/// returned only when that read named the viewer as a user, so a team-only
	/// request never appears and `Detailed` is always true for it. The one
	/// exception is a `Reused` row ([[BPR-1680]]): one of the request's
	/// `Known` pull requests, returned as the search found it with no detail
	/// read; the host takes its detail from the refresh's retained read, which
	/// also decides whether a requested row is the viewer's.
	struct personal_discovery_row
	{
		core::pull_request_number Number;
		std::string               Title;
		std::string               Author;
		bool                      Detailed         = false;
		std::uint32_t             ReviewersAwaited = 0U;
		/// Retained reads carry only the head and submitted-review evidence needed by Home.
		std::optional<commit_oid>                     HeadOid;
		std::vector<personal_discovery_review>        Reviews;
		std::vector<core::queue_review_request_event> ReviewRequests;
		bool                                          Closed = false;
		/// Read only on closure. A missing fact cannot distinguish a merge.
		std::optional<bool>            Merged = std::nullopt;
		std::optional<bool>            Draft  = std::nullopt;
		std::optional<github_actor_id> AuthorIdentity;
		core::queue_waiting_facts      Waiting;
		/// Required title/reviews are complete; only the added summary hit a bound.
		bool WaitingLimited = false;
		/// [[BPR-1407]]. Age, size and comment count from the pull request read.
		core::queue_change_facts Change;
		/// [[BPR-1680]]. A search row for a `Known` pull request, not read again.
		bool Reused = false;
		/// [[BPR-1680]]. The repository of the request the row belongs to, as
		/// the request names it.
		core::repository_locator Repository;
		/// [[BPR-1680]]. A retained read: its requested reviewers name the
		/// viewer as a user, not only through a team.
		bool RequestsViewer = false;

		auto operator<=>(const personal_discovery_row&) const = default;
	};

	/// \brief Whether a discovery answer may be trusted to say what is absent.
	enum class personal_discovery_completeness : std::uint8_t {
		/// Every open pull request matching the search was read.
		complete,
		/// GitHub reported its search incomplete.
		incomplete_results,
		/// More matched than one bounded page holds.
		result_limit,
		/// More requested rows than the detail reads could confirm.
		detail_limit,
	};

	/// \brief [[BPR-1680]]. What one discovery read cost, for the diagnostics
	/// log: the wire requests it sent, how long it waited for its turn on the
	/// provider's lane after it was submitted, and how long it then ran.
	/// [[BPR-1744]]. Of that run, how long its account operation took
	/// to begin and how long its requests spent in the transport, and how
	/// many of its answers were HTTP 403, 429 or 5xx or timed out, optional
	/// reads' included (`core::discovery_diagnosis`).
	struct personal_discovery_cost
	{
		std::uint32_t Requests               = 0U;
		std::uint32_t WaitMilliseconds       = 0U;
		std::uint32_t RunMilliseconds        = 0U;
		std::uint32_t CredentialMilliseconds = 0U;
		std::uint32_t WireMilliseconds       = 0U;
		std::uint32_t Forbidden              = 0U;
		std::uint32_t Throttled              = 0U;
		std::uint32_t ServerErrors           = 0U;
		std::uint32_t Timeouts               = 0U;
		/// Last attempted operation and observed status only; no URL or response content.
		diagnostic_paged_operation LastReadOperation = diagnostic_paged_operation::none;
		std::uint16_t              LastHttpStatus    = 0U;

		core::discovery_work Work;

		auto operator<=>(const personal_discovery_cost&) const = default;
	};

	/// \brief [[BPR-1874]]. A pull request a batched retained read asked for
	/// and could not read, and why.
	struct personal_discovery_unread
	{
		core::pull_request_number Number;
		github_provider_error     Error;

		auto operator<=>(const personal_discovery_unread&) const = default;
	};

	struct personal_discovery_success
	{
		personal_discovery_request          Request;
		std::vector<personal_discovery_row> Rows;
		personal_discovery_completeness     Completeness = personal_discovery_completeness::complete;
		github_rate_limit_state             RateLimits;
		personal_discovery_cost             Cost;
		/// [[BPR-1874]]. A batched retained read's pull requests that could
		/// not be read on their own, with why, while the rest were read.
		std::vector<personal_discovery_unread> Unread;

		auto operator<=>(const personal_discovery_success&) const = default;
	};

	struct personal_discovery_error
	{
		personal_discovery_request Request;
		github_provider_error      Error;
		personal_discovery_cost    Cost;

		auto operator<=>(const personal_discovery_error&) const = default;
	};

	struct personal_discovery_cancelled
	{
		personal_discovery_request Request;
		personal_discovery_cost    Cost;

		auto operator<=>(const personal_discovery_cancelled&) const = default;
	};

	using personal_discovery_completion         = std::variant<personal_discovery_success,
															   personal_discovery_error,
															   personal_discovery_cancelled>;
	using personal_discovery_completion_handler = std::function<void(personal_discovery_completion)>;

	/// \brief Reads the viewer's pull requests of one saved repository.
	///
	/// \details The same submission contract as the pull request port: a
	/// submission that returns normally invokes its completion exactly once,
	/// possibly before returning; cancellation is advisory.
	class personal_discovery_port
	{
	public:
		virtual ~personal_discovery_port()                                        = default;
		virtual void discover(personal_discovery_request            aRequest,
							  personal_discovery_completion_handler aCompletion)  = 0;
		virtual void cancel_discovery(const personal_discovery_request& aRequest) = 0;
	};
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_PERSONAL_DISCOVERY_PORT_HPP
