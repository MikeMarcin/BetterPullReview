#ifndef BPR_APPLICATION_BABYSITTING_HOST_HPP
#define BPR_APPLICATION_BABYSITTING_HOST_HPP

#include "bpr/application/babysitting_projection.hpp"
#include "bpr/application/personal_discovery_host.hpp"
#include "bpr/application/port.hpp"
#include "bpr/application/pull_request_activity_host.hpp"
#include "bpr/application/review_mutation_application_host.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/babysitting_preparation.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/uninteresting_updates.hpp"

#include <compare>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

/// \file
/// \brief RFC-BPR-0138 ([[BPR-2552]]). Reads the profile's babysat pull
/// requests on their own cycle, hands each read to the core, keeps what it
/// decided and tells me about a raise.
/// \details One host per profile, with one timer. While an account session is
/// adopted and babysitting is not paused, each cycle sends one batched read of
/// every pull request babysat for that account: 60 seconds while a check runs
/// or a merge state is not computed, 300 otherwise
/// (`core::babysat_cycle_seconds`). While the remaining rate limit the last
/// answer reported is under `core::babysat_rate_floor`, nothing is sent until
/// it resets. The core decides; the host performs the read, the store's writes
/// and the posting. It writes nothing to GitHub and starts no agent.
namespace bpr::application {
	/// \brief One batched read of the babysat pull requests of one account.
	struct babysat_read_request
	{
		/// The accepted account session the read runs under.
		personal_discovery_session Session;
		/// This read's identity; its other fields are the session's.
		core::github_session_request_context Context;
		/// Sorted and unique, every one of the session's host and account, at
		/// most `core::maximum_babysat_pull_requests`.
		std::vector<core::pull_request_ref> PullRequests;

		auto operator<=>(const babysat_read_request&) const = default;
	};

	/// \brief The identity of a pending user request on the fresh read.
	/// Only the in-flight press can carry it back to the provider. The core,
	/// saved state and status continue to name the reviewer by login.
	struct babysat_reviewer_identity
	{
		std::string Login;
		std::string PullRequestNode;
		std::string UserNode;

		auto operator<=>(const babysat_reviewer_identity&) const = default;
	};

	/// \brief What the read held for one pull request, or why it could not.
	struct babysat_read_result
	{
		core::pull_request_ref            Ref;
		std::optional<core::babysat_read> Read;
		/// Meaningful only without `Read`.
		core::babysat_read_failure Failure = core::babysat_read_failure::unreachable;

		std::vector<babysat_reviewer_identity> Users;

		auto operator<=>(const babysat_read_result&) const = default;
	};

	struct babysat_read_answer
	{
		/// One for each pull request asked about that the answer speaks of.
		std::vector<babysat_read_result> Results;
		/// The whole read failed: every pull request asked about takes it.
		std::optional<core::babysat_read_failure> Failure;
		/// `X-RateLimit-Remaining` and `X-RateLimit-Reset` of the answer.
		std::optional<std::uint32_t> RateRemaining;
		std::optional<std::int64_t>  RateReset;
		/// A rate limit's `Retry-After`, in seconds.
		std::optional<std::uint32_t> RetryAfter;
		/// Wire requests the read sent.
		std::uint32_t Requests = 0U;

		auto operator<=>(const babysat_read_answer&) const = default;
	};

	using babysat_read_completion = std::function<void(babysat_read_answer)>;

	/// \brief The provider's babysat read.
	/// \details A submission that returns normally invokes its completion
	/// exactly once, possibly before returning, on any thread.
	class babysat_read_port
	{
	public:
		virtual ~babysat_read_port()                                                                  = default;
		virtual void read_babysat(babysat_read_request aRequest, babysat_read_completion aCompletion) = 0;
	};

	/// \brief RFC-BPR-0139 ([[BPR-2555]]). One act, sent under the account
	/// session babysitting reads with.
	struct babysat_act_request
	{
		personal_discovery_session           Session;
		core::github_session_request_context Context;
		core::pull_request_ref               Ref;
		/// A rerun of one check's failed jobs, or a merge of the base naming
		/// the head it expects, or the pressed request for review.
		core::babysat_act Act;
		/// Only for Ask again naming one user.
		std::optional<babysat_reviewer_identity> Reviewer;

		auto operator<=>(const babysat_act_request&) const = default;
	};

	/// \brief What GitHub answered.
	enum class babysat_act_answer_kind : std::uint8_t {
		/// Done, or under way. A review request needs its matching answer.
		done,
		/// Refused with a complete answer: nothing was done.
		refused,
		/// Refused because the branch moved: nothing was done.
		head_moved,
		/// Never sent: no transport, no account, or a request this port does not make.
		not_sent,
		/// Sent, and no complete answer came back.
		lost,
	};

	struct babysat_act_answer
	{
		babysat_act_answer_kind Kind       = babysat_act_answer_kind::not_sent;
		std::uint16_t           HttpStatus = 0U;

		auto operator<=>(const babysat_act_answer&) const = default;
	};

	using babysat_act_completion = std::function<void(babysat_act_answer)>;

	/// \brief The provider's two acts. It sends each request once and never
	/// again on its own; reading before and after is the host's.
	/// \details A submission that returns normally invokes its completion
	/// exactly once, possibly before returning, on any thread.
	class babysat_act_port
	{
	public:
		virtual ~babysat_act_port()                                                                = default;
		virtual void act_babysat(babysat_act_request aRequest, babysat_act_completion aCompletion) = 0;
	};

	/// \brief Whether a local draft associated with a pull request has
	/// commits that are not on its hosted branch, whose head is `aHostedHead`.
	/// Asked before Merge the base in is sent.
	class babysat_local_port
	{
	public:
		virtual ~babysat_local_port() = default;
		/// [[BPR-2563]]. Association alone requires no Git or worktree read.
		virtual void associated_draft(const core::pull_request_ref& aRef, std::function<void(bool)> aCompletion)                                                     = 0;
		virtual void local_commits(const core::pull_request_ref& aRef, const std::string& aHostedHead, std::function<void(core::babysat_local_commits)> aCompletion) = 0;
	};

	class local_draft_store;
	/// A preparatory run cannot choose between two associated drafts.
	[[nodiscard]] auto babysat_feedback_draft(local_draft_store& aStore, const core::pull_request_ref& aRef) -> std::optional<core::local_draft>;
	class author_git_port;
	/// \brief RFC-BPR-0139 ([[BPR-2556]]). Whether a local draft associated
	/// with `aRef` has commits its hosted head `aHostedHead` lacks, read with
	/// the author's own Git (status, then counting): `none` when no draft is
	/// associated, `pushed` when every associated draft's branch is at or
	/// behind the hosted head, `unpushed` when one is ahead, `unknown` when
	/// any of it cannot be read. Blocks; run it on an effect lane.
	[[nodiscard]] auto babysat_local_commits_of(local_draft_store& aStore, author_git_port* aGit, const core::pull_request_ref& aRef, const std::string& aHostedHead, std::stop_token aStop)
		-> core::babysat_local_commits;

	/// \brief RFC-BPR-0141 ([[BPR-2561]]). One preparation run as the host
	/// launches it: the pressed control of its kind, started by babysitting.
	struct babysat_preparation_launch
	{
		/// The core's identity for the run; `cancel` names it.
		std::uint64_t                  Run = 0U;
		core::pull_request_ref         Ref;
		core::babysat_preparation_kind Kind = core::babysat_preparation_kind::check_failure;
		std::string                    Subject;
		std::string                    Head;
		/// The pressed control's entry point: the same brief, built-in prompt
		/// and read-only grants (AC02). None where that control is not built.
		std::optional<core::agent_entry_point> EntryPoint;

		auto operator<=>(const babysat_preparation_launch&) const = default;
	};

	/// \brief How a preparation run ended, as the agent's process said.
	enum class babysat_preparation_end : std::uint8_t {
		answered,
		failed,
		/// The agent's own usage limit stopped it.
		usage_limited,
	};

	struct babysat_preparation_answer
	{
		babysat_preparation_end End = babysat_preparation_end::failed;
		/// What the agent reported the run cost; none when it reported none.
		std::optional<core::agent_cost> Cost;
		/// The answer, an agent's claim. The host never reads it for an act:
		/// it is handed to the prepared-answer observer and nothing else (AC03).
		std::string                                    Text;
		std::optional<core::babysat_prepared_feedback> Feedback;

		auto operator<=>(const babysat_preparation_answer&) const = default;
	};

	using babysat_preparation_completion = std::function<void(babysat_preparation_answer)>;

	/// \brief The agent machinery a preparation run is launched on.
	/// \details A launch that returns normally invokes its completion exactly
	/// once, possibly before returning, on any thread, unless it is cancelled
	/// first; a completion after `cancel` is ignored.
	class babysat_preparation_port
	{
	public:
		virtual ~babysat_preparation_port()                                                                  = default;
		virtual void prepare(babysat_preparation_launch aLaunch, babysat_preparation_completion aCompletion) = 0;
		/// \brief Stops the run `aRun` if it is still going.
		virtual void cancel(std::uint64_t aRun) = 0;
	};

	/// \brief The profile's babysitting store.
	class babysitting_store_port
	{
	public:
		virtual ~babysitting_store_port() = default;
		/// \brief Writes the whole state. False when it could not.
		[[nodiscard]] virtual auto store(const core::babysitting_state& aState) -> bool = 0;
	};

	/// \brief The one timer and the desktop's notification surface are the
	/// activity notifications' ports: a single shot rearmed after each read,
	/// and a post of a title and a body.
	using babysitting_timer_port = pull_request_activity_timer_port;
	using babysitting_sink_port  = pull_request_activity_sink_port;

	/// \brief The title of a babysat pull request's notification: "#17 Fix the
	/// cache key on Windows", or "#17" while its title is not known.
	/// \details The owner, 2026-12-08 ([[BPR-2553]] design round): "Drop the
	/// \"Babysat pull requests:\" prefix ... You recognize your own pull
	/// request by its title faster than by its number."
	[[nodiscard]] auto babysat_notification_title(const core::pull_request_ref& aRef, const std::string& aTitle) -> std::string;

	/// \brief Its body: what happened, then the repository, "build-linux
	/// failed · octo-org/review-repository". Made of check names, logins,
	/// counts and short commit ids; never source or comment text.
	[[nodiscard]] auto babysat_notification_body(const core::pull_request_ref& aRef, const core::babysat_event& aEvent, const std::string& aBase) -> std::string;

	/// \brief Whether a decision is told: a raise, and the end by a merge,
	/// which is said once.
	[[nodiscard]] auto babysat_notifies(const core::babysat_event& aEvent) noexcept -> bool;

	struct babysitting_statistics
	{
		std::uint64_t Reads       = 0U;
		std::uint64_t Requests    = 0U;
		std::uint64_t Failed      = 0U;
		std::uint64_t RateLimited = 0U;
		/// Cycles the rate floor held back.
		std::uint64_t Floored = 0U;
		std::uint64_t Raised  = 0U;
		std::uint64_t Posted  = 0U;
		std::uint64_t Stale   = 0U;
		/// RFC-BPR-0139. Acts sent, and acts the read just before declined.
		std::uint64_t ActsSent     = 0U;
		std::uint64_t ActsDeclined = 0U;
		/// RFC-BPR-0141. Preparation runs launched, cancelled through the
		/// port (Stop, Pause, off, the time limit, shutdown), and completions
		/// that came after their run was settled.
		std::uint64_t Prepared            = 0U;
		std::uint64_t PreparationsStopped = 0U;
		std::uint64_t PreparationsStale   = 0U;
		/// RFC-BPR-0144. Presses taken, and pressed writes sent.
		std::uint64_t Presses     = 0U;
		std::uint64_t PressesSent = 0U;

		auto operator<=>(const babysitting_statistics&) const = default;
	};

	/// \brief The host's clock, whole seconds since the epoch.
	using babysitting_clock = std::function<std::int64_t()>;

	class babysitting_host final
	{
	public:
		babysitting_host(babysat_read_port&                   aProvider,
						 babysitting_store_port&              aStore,
						 effect_executor&                     aEffects,
						 decision_executor&                   aDecisions,
						 babysitting_timer_port&              aTimer,
						 babysitting_sink_port&               aSink,
						 babysitting_clock                    aClock,
						 core::babysitting_state              aLoaded,
						 std::shared_ptr<diagnostic_log_port> aLog              = { },
						 babysat_act_port*                    aActs             = nullptr,
						 babysat_local_port*                  aLocal            = nullptr,
						 babysat_preparation_port*            aPreparation      = nullptr,
						 babysitting_timer_port*              aPreparationTimer = nullptr);
		~babysitting_host();

		babysitting_host(const babysitting_host&)                    = delete;
		auto operator=(const babysitting_host&) -> babysitting_host& = delete;
		babysitting_host(babysitting_host&&)                         = delete;
		auto operator=(babysitting_host&&) -> babysitting_host&      = delete;

		/// \brief Adopts the profile's account session, or none (signed out).
		/// \details A new session reads at once; the same again changes
		/// nothing; none stops reading. Babysitting is kept either way.
		void adopt(std::optional<personal_discovery_session> aSession);
		/// \brief Babysit. Writes nothing to GitHub and reads it at once: the
		/// account's batched read is sent now, or as soon as the one in flight
		/// answers, unless the rate floor, a rate limit's wait or Pause holds
		/// reads back. The owner, 2026-12-08: "Read it immediately."
		[[nodiscard]] auto start(const core::pull_request_ref& aRef, bool aAuthored, bool aOpen, std::string aTitle = { }, bool aReviewed = false) -> std::optional<core::babysit_refusal>;
		/// \brief RFC-BPR-0140 ([[BPR-2559]]). I submitted a review on the pull
		/// request: with the setting on, it is babysat as reviewed.
		void reviewed(const core::pull_request_ref& aRef, std::string aTitle = { });
		/// \brief RFC-BPR-0140. My returning point on a reviewed babysat pull
		/// request: I reviewed `aHead`, or it was marked Seen, shown against
		/// the merge base `aBase`.
		void returning(const core::pull_request_ref& aRef, std::string aHead, std::string aBase);
		/// \brief The setting that babysits every pull request I review.
		void               set_babysit_reviewed(bool aOn);
		[[nodiscard]] auto babysit_reviewed() const noexcept -> bool;
		/// \brief Reviewed pull requests whose new head has no decided update.
		[[nodiscard]] auto updates_due() const -> std::vector<core::pull_request_ref>;
		/// \brief Records one classified update of a reviewed babysat pull
		/// request whose row is `aItem`. True when the row's head is to be
		/// marked Seen for me now; the caller records that Seen and reads no
		/// comment.
		[[nodiscard]] auto decide_update(const core::queue_item& aItem, const core::update_classification& aClassification, const core::babysat_update_facts& aFacts) -> bool;
		/// \brief Show as new on a reviewed row: the head Seen named before the
		/// automatic Seen, which the caller restores; none when nothing was
		/// marked Seen for me.
		[[nodiscard]] auto show_as_new(const core::pull_request_ref& aRef) -> std::optional<std::string>;
		/// \brief Stop babysitting.
		void stop(const core::pull_request_ref& aRef);
		/// \brief Remove from Babysitting: an ended pull request leaves the
		/// profile now with its log, and the store is written. Nothing for one
		/// still babysat.
		void remove(const core::pull_request_ref& aRef);
		/// \brief Pause babysitting, or resume it: while paused no babysat read
		/// is sent for any pull request.
		void pause(bool aPaused);
		/// \brief I opened the pull request or its log.
		void look(const core::pull_request_ref& aRef, std::string aTitle = { });
		/// \brief Babysitting options… for one babysat pull request. Turning an
		/// act on is the gesture that gives its babysitting grant; turning it
		/// off ends it.
		void set_options(const core::pull_request_ref& aRef, const core::babysat_options& aOptions);
		/// \brief RFC-BPR-0139. The grant one act of one pull request holds
		/// now; none when it holds none.
		[[nodiscard]] auto grant(const core::pull_request_ref& aRef, core::babysat_act_kind aAct) const -> babysitting_grant;
		/// \brief The Settings defaults new babysitting takes.
		void               set_defaults(const core::babysat_options& aOptions);
		[[nodiscard]] auto defaults() const noexcept -> const core::babysat_options&;
		/// \brief Adopts a whole babysitting state, as an attended look seeds
		/// one: writes it and reads at once.
		void restore(core::babysitting_state aState);
		/// \brief The timer fired.
		void tick();
		/// \brief RFC-BPR-0144 ([[BPR-2567]]). Check now: the account's
		/// batched read is sent now, or as soon as the one in flight answers.
		void check_now();
		/// \brief A press of Rerun, Merge the base in or Ask again on the
		/// status: under a one-shot grant of its own, GitHub is read at once,
		/// the core confirms the write on that read, it is recorded and then
		/// sent once. False, and nothing done, when the pull request is not
		/// babysat for the adopted account, the act is not a pressed one, or
		/// a write is already on its way.
		[[nodiscard]] auto press(const core::pull_request_ref& aRef, const core::babysat_act& aAct) -> bool;

		// --- RFC-BPR-0141 ([[BPR-2561]]): preparation runs ----------------------

		/// \brief The agent set up, which preparation runs would use; none
		/// while no agent is set up, and then nothing runs.
		void set_preparation_agent(std::optional<core::babysat_preparation_agent> aAgent);
		/// \brief Whether a run I started (any agent run of the profile not
		/// started by babysitting) is active. While it is, a preparation run
		/// waits; when it ends, the next waiting one starts.
		void set_user_runs_active(bool aActive);
		/// \brief Asks for a preparation run. It starts now, waits behind a run
		/// I started or another preparation run, or is refused with why; a
		/// reached limit is one quiet note.
		auto prepare(const core::babysat_preparation_request& aRequest) -> core::babysat_preparation_admission;
		/// \brief The preparation timer fired: a run past its time is stopped.
		void preparation_tick();
		/// \brief Told the run and its answer when a prepared answer arrives,
		/// on the decision lane. Nothing else reads the answer.
		void set_answer_observer(std::function<void(const core::babysat_preparation_run&, const std::string&)> aObserver);
		/// \brief The preparation runs waiting to start, oldest first.
		[[nodiscard]] auto waiting_preparations() const -> std::vector<core::babysat_preparation_request>;
		/// \brief What preparation starts was said at the profile's first Babysit.
		void state_preparation();
		/// \brief Discards one prepared answer.
		void discard(std::uint64_t aRun);
		/// \brief The Settings budget.
		void set_budget(const core::babysat_preparation_budget& aBudget);
		/// \brief One window gesture; a refused Babysit says why.
		[[nodiscard]] auto apply(const babysitting_intent& aIntent) -> std::optional<core::babysit_refusal>;
		/// \brief What windows show.
		[[nodiscard]] auto projection() const -> babysitting_projection;
		/// \brief Called on the decision lane after the state changed, so Home
		/// can follow `state()`.
		void set_observer(std::function<void()> aObserver);
		/// \brief A notification was clicked: the pull request it told about.
		[[nodiscard]] auto activate() -> std::optional<core::pull_request_ref>;

		void               shutdown() noexcept;
		[[nodiscard]] auto state() const noexcept -> const core::babysitting_state&;
		/// \brief The reset time of the rate limit holding babysat reads back;
		/// none when nothing holds them back.
		[[nodiscard]] auto rate_floor_until() const noexcept -> std::optional<std::int64_t>;
		[[nodiscard]] auto statistics() const noexcept -> babysitting_statistics;
		/// \brief No read and no write running or waiting.
		[[nodiscard]] auto quiescent() const noexcept -> bool;
		/// \brief Seconds the timer was last set to; none when not set.
		[[nodiscard]] auto scheduled() const noexcept -> std::optional<std::uint32_t>;

	private:
		struct implementation;
		std::shared_ptr<implementation> Impl;
	};
} // namespace bpr::application

#endif
