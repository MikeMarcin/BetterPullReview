#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_BABYSITTING_PREPARATION_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_BABYSITTING_PREPARATION_HPP

/// \file
/// \brief RFC-BPR-0141 ([[BPR-2561]]). Preparation runs: babysitting has an
/// agent prepare the answer I will want, under a budget.
///
/// \details A preparation run is one of four questions BetterPullReview
/// already asks on a press, started by babysitting for a babysat pull request
/// instead. The owner settled that turning Babysit on is the press (D07), so
/// a babysat pull request has preparation from that moment where an agent is
/// set up; Agent preparation in Babysitting Options… turns it off for one
/// pull request and a Settings default for new ones.
///
/// The core decides whether a run is admitted, must wait, or is refused, from
/// the profile's state, the agent set up and whether a run I started is
/// active, at a time the host supplies. It records each run (which is also the
/// once-per-subject memory), settles it, cancels it on Stop, Pause or the
/// option turned off, notes a reached limit once, and says the words the
/// statement, the options, the prepared mark and the log use. It launches
/// nothing and reads no clock: the host performs the run and its cancellation.

#include "bpr/core/agent_chat_scope.hpp"
#include "bpr/core/agent_cost.hpp"
#include "bpr/core/agent_setup.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/uninteresting_updates.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// \brief "Why the check failed", "Evaluate feedback", "What changed",
	/// "Was this addressed".
	[[nodiscard]] auto label(babysat_preparation_kind aKind) noexcept -> std::string_view;
	[[nodiscard]] auto name(babysat_preparation_kind aKind) noexcept -> std::string_view;
	[[nodiscard]] auto name(babysat_preparation_outcome aOutcome) noexcept -> std::string_view;

	/// \brief The pressed control a kind's run is: the same entry point, and
	/// so the same brief, built-in prompt and read-only grants (AC02). None
	/// for Evaluate feedback while RFC-BPR-0123's question is not built.
	[[nodiscard]] auto babysat_preparation_entry_point(babysat_preparation_kind aKind) noexcept -> std::optional<agent_entry_point>;

	/// \brief Whether the agent reports what a run cost. Established for
	/// [[BPR-2561]]: only Claude Code's result frame carries a figure
	/// (`total_cost_usd`, RFC-BPR-0101); Codex (either protocol), Antigravity
	/// CLI and a plain-text harness report none BPR reads.
	[[nodiscard]] auto setup_agent_reports_cost(setup_agent aAgent) noexcept -> bool;

	/// \brief The agent babysitting would have prepare answers: the one set up.
	struct babysat_preparation_agent
	{
		/// As the setup names it: "Claude Code".
		std::string Name;
		bool        ReportsCost = false;
		/// RFC-BPR-0143. The check tools a prepared Why the check failed would
		/// use: exactly those named, or none.
		std::vector<std::string> CheckTools;

		auto operator<=>(const babysat_preparation_agent&) const = default;
	};

	/// \brief Why a preparation run does not start. Stored in a log entry's
	/// count: append only.
	enum class babysat_preparation_refusal : std::uint8_t {
		none,
		/// Not babysat, or its babysitting ended.
		not_babysat,
		/// Babysitting is paused.
		paused,
		/// Agent preparation is off for the pull request.
		off,
		/// No agent is set up.
		no_agent,
		/// This kind, subject and head was asked about once already.
		asked,
		/// The pull request's runs in the window are spent.
		pull_request_limit,
		/// The profile's runs in the window are spent.
		profile_limit,
		/// The reported spend in the window is reached.
		spend_limit,
	};
	[[nodiscard]] auto name(babysat_preparation_refusal aRefusal) noexcept -> std::string_view;

	/// \brief Whether a refusal is a limit of the budget: noted once, quietly.
	[[nodiscard]] constexpr auto babysat_preparation_limit(const babysat_preparation_refusal aRefusal) noexcept -> bool
	{
		return aRefusal == babysat_preparation_refusal::pull_request_limit || aRefusal == babysat_preparation_refusal::profile_limit
			|| aRefusal == babysat_preparation_refusal::spend_limit;
	}

	/// \brief Why an admitted run waits.
	enum class babysat_preparation_wait : std::uint8_t {
		none,
		/// A run I started is active: a preparation run never holds one up.
		user_run,
		/// Another preparation run is running: one at a time per profile.
		one_at_a_time,
	};

	/// \brief One run babysitting would start.
	struct babysat_preparation_request
	{
		pull_request_ref         Ref;
		babysat_preparation_kind Kind = babysat_preparation_kind::check_failure;
		std::string              Subject;
		std::string              Head;
		/// The time of the raise's log entry it is for, if any.
		std::optional<std::int64_t> Cause;

		auto operator<=>(const babysat_preparation_request&) const = default;
	};

	/// \brief What the host knows when it asks.
	struct babysat_preparation_facts
	{
		/// None while no agent is set up.
		std::optional<babysat_preparation_agent> Agent;
		/// A run I started (any agent run of the profile not started by
		/// babysitting) is active.
		bool UserRunActive = false;
	};

	struct babysat_preparation_admission
	{
		babysat_preparation_refusal Refusal = babysat_preparation_refusal::none;
		/// Meaningful only without a refusal: `none` starts now.
		babysat_preparation_wait Wait = babysat_preparation_wait::none;

		[[nodiscard]] auto starts() const noexcept -> bool { return Refusal == babysat_preparation_refusal::none && Wait == babysat_preparation_wait::none; }

		auto operator<=>(const babysat_preparation_admission&) const = default;
	};

	/// \brief Whether a preparation run may start now, must wait, or is
	/// refused. Deterministic: `aNow` is the only time read.
	///
	/// \details In order: babysat and not paused, Agent preparation on, an
	/// agent set up, never asked (kind, subject and head), the pull request's
	/// runs, the profile's runs and, where the agent reports cost, the spend
	/// in the budget's window. Then a run I started, or another preparation
	/// run, makes it wait.
	[[nodiscard]] auto admit_babysat_preparation(const babysitting_state& aState, const babysat_preparation_request& aRequest, const babysat_preparation_facts& aFacts,
												 std::int64_t aNow) -> babysat_preparation_admission;

	/// \brief Runs of the pull request, or of the profile with none, started
	/// in the window ending at `aNow`.
	[[nodiscard]] auto babysat_preparations_in_window(const babysitting_state& aState, const std::optional<pull_request_ref>& aRef, std::int64_t aNow) -> std::uint32_t;
	/// \brief Reported spend of the profile's runs started in the window.
	[[nodiscard]] auto babysat_preparation_spend(const babysitting_state& aState, std::int64_t aNow) -> agent_cost;
	/// \brief The running preparation run, if any.
	[[nodiscard]] auto running_babysat_preparation(const babysitting_state& aState) noexcept -> const babysat_preparation_run*;
	[[nodiscard]] auto find_babysat_preparation(const babysitting_state& aState, std::uint64_t aId) noexcept -> const babysat_preparation_run*;

	struct babysat_preparation_begun
	{
		babysitting_state State;
		/// The run's identity; zero when it was not admitted.
		std::uint64_t Id = 0U;
	};

	/// \brief Records an admitted run as started by babysitting, with the
	/// agent it runs on. Nothing unless `admit_babysat_preparation` says it
	/// starts now.
	[[nodiscard]] auto begin_babysat_preparation(babysitting_state aState, const babysat_preparation_request& aRequest, const babysat_preparation_facts& aFacts, std::int64_t aNow)
		-> babysat_preparation_begun;

	/// \brief A running run ended: answered, failed, timed out or usage
	/// limited, with the cost the agent reported. Logged quietly on its pull
	/// request. Nothing for a run that is not running.
	[[nodiscard]] auto settle_babysat_preparation(babysitting_state aState, std::uint64_t aId, babysat_preparation_outcome aOutcome, std::optional<agent_cost> aCost, std::int64_t aNow)
		-> babysitting_state;

	/// \brief Cancels every running run of the pull request, or of the
	/// profile with none (Stop, Pause, Agent preparation off).
	[[nodiscard]] auto cancel_babysat_preparations(babysitting_state aState, const std::optional<pull_request_ref>& aRef, std::int64_t aNow) -> babysitting_state;

	/// \brief The running run that has run longer than the budget allows, if any.
	[[nodiscard]] auto overdue_babysat_preparation(const babysitting_state& aState, std::int64_t aNow) noexcept -> std::optional<std::uint64_t>;
	/// \brief When the running run's time is up; none when nothing runs.
	[[nodiscard]] auto babysat_preparation_deadline(const babysitting_state& aState) noexcept -> std::optional<std::int64_t>;

	/// \brief A limit reached: one quiet note on the pull request, once per
	/// limit in the budget's window. Nothing for any other refusal, or when
	/// the same limit was noted in the window.
	[[nodiscard]] auto note_babysat_preparation_limit(babysitting_state aState, const pull_request_ref& aRef, babysat_preparation_refusal aRefusal, std::int64_t aNow) -> babysitting_state;

	/// \brief RFC-BPR-0141 ([[BPR-2562]]). Keeps an answered run's answer,
	/// cut to `maximum_babysat_prepared_answer_bytes` at a character boundary.
	/// Nothing for a run that did not answer.
	[[nodiscard]] auto keep_babysat_prepared_answer(babysitting_state aState, std::uint64_t aId, std::string_view aAnswer) -> babysitting_state;

	/// \brief The answered runs of a pull request whose answers wait there,
	/// not discarded, newest first: where each is shown with its mark.
	[[nodiscard]] auto babysat_prepared_answers(const babysitting_state& aState, const pull_request_ref& aRef) -> std::vector<babysat_preparation_run>;

	/// \brief I discarded a prepared answer with one press.
	[[nodiscard]] auto discard_babysat_preparation(babysitting_state aState, std::uint64_t aId) -> babysitting_state;

	/// \brief The profile's first Babysit says once what preparation starts.
	[[nodiscard]] auto state_babysat_preparation(babysitting_state aState) -> babysitting_state;

	/// \brief The Settings budget.
	[[nodiscard]] auto set_babysat_preparation_budget(babysitting_state aState, const babysat_preparation_budget& aBudget) -> babysitting_state;

	/// \brief Drops runs whose pull request's babysitting is gone, and keeps
	/// the newest `maximum_babysat_preparation_runs`.
	[[nodiscard]] auto prune_babysat_preparations(babysitting_state aState) -> babysitting_state;

	/// \brief The runs of one babysitting, oldest first: its log's run list.
	[[nodiscard]] auto babysat_preparations_of(const babysitting_state& aState, const babysat_pull_request& aPullRequest) -> std::vector<babysat_preparation_run>;
	/// \brief The answers prepared for the raise logged at `aCause`: the
	/// kinds' words of its answered runs, "Why the check failed".
	[[nodiscard]] auto babysat_prepared_for(const babysitting_state& aState, const pull_request_ref& aRef, std::int64_t aCause) -> std::vector<std::string>;

	// --- RFC-BPR-0141 ([[BPR-2562]]): a pull request I reviewed ------------------

	/// \brief The most conversations one update asks Was this addressed about.
	inline constexpr std::size_t maximum_babysat_addressed_per_update = 5U;

	/// \brief One review conversation of a reviewed pull request, as an update
	/// left it.
	struct babysat_update_conversation
	{
		/// The conversation's identity in the pull request; the run's subject.
		std::string Identity;
		/// The file it is on; empty for one on no file.
		std::string Path;
		bool        Resolved = false;
		/// I commented in it.
		bool Mine = false;
		/// Whether the update changed its lines; none when that could not be
		/// read, and then whether its file is interesting stands for it.
		std::optional<bool> LinesChanged;

		auto operator<=>(const babysat_update_conversation&) const = default;
	};

	/// \brief The files an update changed that are new to me, sorted by path:
	/// every changed file when the classification was not computed.
	[[nodiscard]] auto babysat_interesting_paths(const update_classification& aClassification) -> std::vector<std::string>;

	/// \brief The preparation runs one classified update of a reviewed babysat
	/// pull request asks for, in the order they are asked.
	///
	/// \details What changed when the update has at least one interesting
	/// file, then Was this addressed for each unresolved conversation on a
	/// file that I commented in and whose lines the update changed, at most
	/// `maximum_babysat_addressed_per_update`, by path and identity. An update
	/// whose files are all uninteresting asks for nothing. Nothing for a pull
	/// request that is not babysat as reviewed. Whether a run starts is
	/// `admit_babysat_preparation`'s: this says only what is due.
	[[nodiscard]] auto babysat_update_preparations(const babysat_pull_request& aPullRequest, const update_classification& aClassification, std::string_view aHead,
												   std::span<const babysat_update_conversation> aConversations) -> std::vector<babysat_preparation_request>;

	// --- Words ----------------------------------------------------------------

	/// \brief What turning Babysit on starts, said once at the profile's first
	/// Babysit and shown again in Babysitting Options…: which questions may
	/// run, with which agent and its check tools, under what budget; without
	/// an agent, why nothing runs.
	[[nodiscard]] auto babysat_preparation_statement(const std::optional<babysat_preparation_agent>& aAgent, const babysat_preparation_budget& aBudget) -> std::string;

	/// \brief The budget in words: "Limits: 6 runs per pull request and 20
	/// in 24 hours, 5 minutes each, $5.00 in 24 hours." Without a reported
	/// cost the spend is left out and "The cost is not known, so only the run
	/// limits apply." follows.
	[[nodiscard]] auto babysat_preparation_budget_words(const babysat_preparation_budget& aBudget, bool aReportsCost) -> std::string;

	/// \brief A refusal as a sentence.
	[[nodiscard]] auto explanation(babysat_preparation_refusal aRefusal, const babysat_preparation_budget& aBudget) -> std::string;

	/// \brief The prepared mark: "Prepared by babysitting about 1a2b3c4";
	/// the time is the presenter's to say.
	[[nodiscard]] auto babysat_prepared_mark(const babysat_preparation_run& aRun) -> std::string;
	/// \brief When the head moved since the run's commit: "The head has moved
	/// to 5d6e7f8 since. This answer is not replaced without a new run."
	/// Empty when it has not, or the current head is not known.
	[[nodiscard]] auto babysat_prepared_moved(const babysat_preparation_run& aRun, std::string_view aCurrentHead) -> std::string;
	/// \brief How a run ended, for the log's run list: "Answered", "Failed",
	/// "Stopped after 5 min", "Usage limit", "Cancelled", "Running".
	[[nodiscard]] auto babysat_preparation_outcome_words(babysat_preparation_outcome aOutcome, const babysat_preparation_budget& aBudget) -> std::string;
	/// \brief A short commit as the log says it.
	[[nodiscard]] auto babysat_short_commit(std::string_view aHead) -> std::string;
} // namespace bpr::core

#endif
