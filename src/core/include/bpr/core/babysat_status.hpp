#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_BABYSAT_STATUS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_BABYSAT_STATUS_HPP

/// \file
/// \brief RFC-BPR-0144 ([[BPR-2567]]). A babysat pull request's status and
/// its one button.
///
/// \details The status is what an agent in a terminal would have answered
/// when asked how the pull request stands: where it stands, what is wrong,
/// what the button will do, and one primary button. The core assembles it
/// from facts babysitting observed and answers an agent prepared earlier; no
/// agent runs to write it. The button is the core's choice, one per raise
/// (RFC-BPR-0144's table). Three buttons send one write each, Rerun, Merge the
/// base in and Ask again; the core gives the write and confirms it on a read
/// made just before it is sent. The others open something and write nothing.

#include "bpr/core/babysitting.hpp"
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
	/// \brief The one primary button of a status.
	enum class babysat_button : std::uint8_t {
		/// Read the pull request at once.
		check_now,
		/// One write: rerun one check's failed jobs.
		rerun,
		/// Opens Address feedback's first decision on the failure.
		fix_failure,
		/// Opens Address feedback at its current stage.
		address_feedback,
		/// One write: merge the base into the branch, never a rebase.
		merge_base,
		/// Opens the local draft at Merge target in.
		open_conflict,
		/// One write: request the awaited reviewers' review again.
		ask_again,
		/// Opens the pull request on GitHub; merging stays there.
		open_on_github,
	};

	/// \brief The button's words: "Rerun", "Merge the base in".
	[[nodiscard]] auto label(babysat_button aButton) noexcept -> std::string_view;
	/// \brief Returns the stable name for the supplied value.
	[[nodiscard]] auto name(babysat_button aButton) noexcept -> std::string_view;
	/// \brief Whether the button sends one write to GitHub.
	[[nodiscard]] constexpr auto babysat_button_writes(const babysat_button aButton) noexcept -> bool
	{
		return aButton == babysat_button::rerun || aButton == babysat_button::merge_base || aButton == babysat_button::ask_again;
	}

	/// \brief What a prepared Why the check failed says of a failure: the
	/// agent's claim, never a fact.
	enum class babysat_failure_verdict : std::uint8_t {
		/// The answer does not say, or there is none.
		none,
		flaky,
		/// Not caused by this pull request's change.
		unrelated,
		/// Caused by this pull request's change.
		caused,
	};

	/// \brief One answer an agent prepared for the pull request
	/// (RFC-BPR-0141), as the status shows it: condensed, and in full.
	struct babysat_prepared_answer
	{
		babysat_preparation_kind Kind = babysat_preparation_kind::check_failure;
		/// What it was asked about: a check's name for Why the check failed.
		std::string Subject;
		/// The head it was asked about.
		std::string             Head;
		babysat_failure_verdict Verdict = babysat_failure_verdict::none;
		/// The answer in a line, and in full.
		std::string Summary;
		std::string Text;

		auto operator<=>(const babysat_prepared_answer&) const = default;
	};

	/// \brief Where the pull request's response stands in Address feedback
	/// (RFC-BPR-0145), as the workflow reports it.
	enum class babysat_response_stage : std::uint8_t {
		none,
		/// A proposal waits for my decision.
		proposal_ready,
		/// Changes and replies wait to be published.
		result_ready,
		/// Published, and waiting on someone else.
		published,
	};

	struct babysat_response
	{
		babysat_response_stage Stage = babysat_response_stage::none;
		/// Files changed, replies drafted, and questions that need my answer.
		std::uint32_t Files     = 0U;
		std::uint32_t Replies   = 0U;
		std::uint32_t Questions = 0U;

		auto operator<=>(const babysat_response&) const = default;
	};

	struct babysat_status;

	/// A workflow observation is bound to a specific pull request and hosted
	/// head. The workflow owns every run and every write. Babysitting may
	/// only project its stage and announce a newly completed run.
	struct babysat_workflow
	{
		pull_request_ref Ref;
		std::string      Head;
		babysat_response Response;
		bool             Running                                    = false;
		auto             operator<=>(const babysat_workflow&) const = default;
	};

	/// On the transition from running to a decision, record one raise
	/// unless the author is already looking. Return its notification body.
	[[nodiscard]] auto finish_babysat_workflow(babysat_pull_request& aPull, const babysat_workflow& aBefore, const babysat_workflow& aAfter, bool aLooking, std::int64_t aNow) -> std::string;

	/// Bind the latest answers to the current read and response. The agent's
	/// text cannot grant an action or accept a proposed disposition.
	[[nodiscard]] auto babysat_status_with_workflow(const babysitting_state& aState, const babysat_pull_request& aPull, const std::optional<babysat_read>& aRead,
													std::span<const babysat_workflow> aWorkflows, std::optional<authored_next_move> aMove, std::int64_t aNow) -> babysat_status;

	/// \brief One line of what is wrong. A `Claim` is an agent's, shown as
	/// such, and opens in `Full`.
	struct babysat_status_line
	{
		std::string Text;
		bool        Claim = false;
		std::string Full;

		auto operator<=>(const babysat_status_line&) const = default;
	};

	/// \brief What the status shows.
	struct babysat_status
	{
		pull_request_ref Ref;
		std::string      Title;
		/// A raise stands; `Raise` is the one the button answers.
		bool                          Raised = false;
		std::optional<babysat_reason> Raise;
		/// Where it stands: its move, its checks, its reviews, its branch and
		/// its response, one line each.
		std::vector<std::string> Standing;
		/// What is wrong; empty when nothing is raised.
		std::vector<babysat_status_line> Wrong;
		babysat_button                   Button = babysat_button::check_now;
		/// What the button will do, in a line.
		std::string Will;
		/// The write the button sends, for the three that send one.
		std::optional<babysat_act> Act;
		/// The last accepted read; none before the first.
		std::optional<std::int64_t> ReadAt;

		auto operator<=>(const babysat_status&) const = default;
	};

	/// \brief The raises that stand for a babysat pull request, sorted, from
	/// what babysitting remembers and the last read (none before one).
	[[nodiscard]] auto babysat_standing_raises(const babysat_pull_request& aPullRequest, const std::optional<babysat_read>& aRead) -> std::vector<babysat_condition>;

	/// \brief Assembles the status. Deterministic: equal inputs give equal
	/// statuses; no time is read but `aNow`, for how long reviewers waited.
	/// \param aMove Home's next move for the pull request, when Home has one.
	[[nodiscard]] auto babysat_status_of(const babysat_pull_request& aPullRequest, const std::optional<babysat_read>& aRead, std::span<const babysat_prepared_answer> aAnswers,
										 const babysat_response& aResponse, std::optional<authored_next_move> aMove, std::int64_t aNow) -> babysat_status;

	/// \brief Whether a raise stands that I have not looked at since it was
	/// made: a raise in the log after my last look, not withdrawn since.
	[[nodiscard]] auto babysat_raised_unseen(const babysat_pull_request& aPullRequest) noexcept -> bool;

	/// \brief How many babysat pull requests are raised and unseen: the
	/// count on the application's icon and its menu bar or tray item.
	[[nodiscard]] auto babysat_raised_unseen_count(const babysitting_state& aState) noexcept -> std::size_t;

	/// \brief Decides, on the read made immediately before, whether a pressed
	/// write may be sent: what the status offered must still hold. No daily
	/// limit, and a merge whose status said an approval would be dismissed is
	/// sent; one whose answer was lost before is never sent again for the
	/// same head. `none` sends.
	[[nodiscard]] auto confirm_babysat_press(const babysitting_state& aState, const pull_request_ref& aRef, const babysat_act& aAct, const babysat_read& aRead,
											 babysat_local_commits aLocal) -> babysat_act_refusal;
} // namespace bpr::core

#endif
