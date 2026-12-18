#ifndef BPR_CORE_TOUR_FIX_UP_HPP
#define BPR_CORE_TOUR_FIX_UP_HPP

#include "bpr/core/review_tour.hpp"
#include "bpr/core/tour_agent_session.hpp"
#include "bpr/core/tour_head_update.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2679]]. Fixing a tour its pull request moved under, by the
/// agent or by hand. The owner, 2026-12-18, of [[BPR-2676]]'s choices:
/// "there's no agentic way to fix up the tour which is what I really want
/// most of the time", of Pick new lines: it landed on a diff with no word of
/// what to do, and of the trash: it should ask, with Shift skipping the
/// question.
///
/// The core says which stops the agent is asked about and in what words,
/// checks every place the agent answers with against the pull request,
/// makes the proposal the author reads stop by stop, and makes the one edit
/// an Accept is. The host runs the agent; nothing here starts a process,
/// reads a file or reaches GitHub.
namespace bpr::core {
	/// \brief One stop the agent is asked to place again.
	struct tour_fix_target
	{
		tour_stop_id       Stop;
		std::size_t        Number = 0U;
		std::string        Title;
		tour_stop_standing Standing = tour_stop_standing::changed;
		/// Where the stop stands, at the earlier head.
		std::optional<tour_code_destination> From;
		/// Where the comparison found its code at the current head, if it did.
		std::optional<tour_code_destination> Found;
		auto                                 operator==(const tour_fix_target&) const -> bool = default;
	};
	/// \brief What Fix with the agent asks.
	struct tour_fix_request
	{
		/// The stops whose code changed or is gone, in route order. Empty:
		/// nothing to ask, and the action is not offered.
		std::vector<tour_fix_target> Stops;
		/// The question, in the author's voice, as the tour's chat shows it.
		std::string Question;
		auto        operator==(const tour_fix_request&) const -> bool = default;
	};
	/// \brief The request for the tour as it stands: every stop of the
	/// author's own whose code changed in the push or can no longer be found.
	/// Nothing for a read-only tour or one that is not moved.
	[[nodiscard]] auto plan_tour_fix_request(const review_tour& aTour) -> tour_fix_request;
	/// \brief The action's name, counting what it covers: "Fix 2 stops with
	/// Claude", "Fix stop 3 with Claude". `aAgent` is the agent's own name;
	/// empty reads "the agent".
	[[nodiscard]] auto tour_fix_action_words(const tour_fix_request& aRequest, std::string_view aAgent) -> std::string;
	/// \brief What the action does, for its tooltip.
	[[nodiscard]] auto tour_fix_action_detail() noexcept -> std::string_view;

	enum class tour_fix_decision : std::uint8_t {
		pending,
		accepted,
		discarded,
	};
	/// \brief Why the agent's answer for a stop is not proposed.
	enum class tour_fix_refusal : std::uint8_t {
		/// The agent gave no place for it.
		no_answer,
		/// The place is not lines of a head file of the pull request.
		not_in_pull_request,
		/// A published stop, placed in a file the application has not
		/// compared with the current head: there is no comparison to place
		/// its new lines in, so the author picks them in the code.
		not_compared,
	};
	/// \brief A file as a comparison the application made has it at a head:
	/// the after side of that comparison is `Path` at `Commit`. A published
	/// stop's new lines are placed in one, as lines the author picks in the
	/// code are; the core never makes a comparison identity up.
	struct tour_fix_ground
	{
		git_commit_oid              Commit;
		std::string                 Path;
		std::optional<git_blob_oid> Blob;
		file_comparison_digest      Comparison;
		auto                        operator==(const tour_fix_ground&) const -> bool = default;
	};
	/// \brief The grounds the tour itself holds for its current head: the
	/// after-side ranges its stops already have there, in stop order.
	[[nodiscard]] auto tour_fix_grounds(const review_tour& aTour) -> std::vector<tour_fix_ground>;
	/// \brief One stop's fix, as the author reads it before accepting.
	struct tour_stop_fix
	{
		tour_stop_id Stop;
		std::size_t  Number = 0U;
		std::string  Title;
		/// Where it stood.
		std::optional<tour_code_destination> From;
		/// Where the agent puts it, at the current head.
		tour_code_destination To;
		/// The same place as lines of a comparison the application made
		/// (`tour_fix_ground`), when there is one. A published stop always
		/// has it: it is published again on these lines as the author's
		/// choice of them.
		std::optional<tour_source_range> Range;
		/// Its explanation as it is, and as the agent would have it. Equal
		/// when the agent kept the words.
		std::string       Before;
		std::string       After;
		tour_fix_decision Decision                                       = tour_fix_decision::pending;
		auto              operator==(const tour_stop_fix&) const -> bool = default;
	};
	struct tour_unplaced_stop
	{
		tour_stop_id     Stop;
		std::size_t      Number = 0U;
		std::string      Title;
		tour_fix_refusal Reason                                              = tour_fix_refusal::no_answer;
		auto             operator==(const tour_unplaced_stop&) const -> bool = default;
	};
	/// \brief What the agent proposes for a moved tour. Nothing in the tour
	/// changes until the author accepts a stop's fix.
	struct tour_fix_proposal
	{
		/// The head the places are at.
		git_commit_oid                  Head;
		std::vector<tour_stop_fix>      Stops;
		std::vector<tour_unplaced_stop> Unplaced;
		auto                            operator==(const tour_fix_proposal&) const -> bool = default;
	};
	/// \brief The proposal an answer makes. `aSubmitted` is the tour the
	/// agent was shown, whose stop numbers its answer uses; `aCurrent` the
	/// tour now. A move is proposed when it names a stop of `aSubmitted`
	/// that is still in `aCurrent` and still asked about there, and its
	/// lines anchor in the pull request's head files (`aFiles`). Every other
	/// asked stop is `Unplaced` with why. A stop named twice keeps its first
	/// answer. A blank explanation keeps the stop's own words. `aCompared`
	/// are the comparisons with the current head the application has made
	/// beyond those the tour's own stops hold (`tour_fix_grounds`); a
	/// published stop placed in a file with none is `not_compared`.
	[[nodiscard]] auto propose_tour_fix(const review_tour& aSubmitted, const review_tour& aCurrent, std::span<const proposed_stop_move> aMoves, const std::vector<tour_anchor_file>& aFiles, std::span<const tour_fix_ground> aCompared = { })
		-> tour_fix_proposal;
	/// \brief Whether a fix may still be accepted against `aTour`: pending,
	/// its stop in the tour and still asking for a place at the proposal's
	/// head.
	[[nodiscard]] auto acceptable(const review_tour& aTour, const tour_fix_proposal& aProposal, const tour_stop_fix& aFix) -> bool;
	/// \brief Accept: each of `aStops` with an acceptable fix stands on the
	/// agent's lines with the agent's words, and is accepted there with
	/// `aFiles` (the pull request's changed paths) when a press can accept
	/// it. RFC-BPR-0106: the author pressed Accept on a row that showed the
	/// old place, the new place, the new code and both texts, so the
	/// acceptance is the author's own. A stop with a `Range` takes it as the
	/// author's choice of lines, as Use these lines does, so a published stop
	/// is published again there, linked with its earlier comment, which
	/// stays; a stop without one takes the place as its destination. One
	/// revision-bound edit Undo takes back, whatever the number of stops;
	/// nothing when none of them can be accepted.
	[[nodiscard]] auto prepare_tour_fix_accept(const review_tour& aTour, const tour_fix_proposal& aProposal, std::span<const tour_stop_id> aStops, std::span<const std::string> aFiles) -> std::optional<tour_command>;
	/// \brief The stops of the proposal whose fix is still acceptable, for
	/// Accept all.
	[[nodiscard]] auto acceptable_fixes(const review_tour& aTour, const tour_fix_proposal& aProposal) -> std::vector<tour_stop_id>;
	/// \brief Records a decision on the proposal; false for an unknown stop
	/// or one already decided.
	auto decide_tour_fix(tour_fix_proposal& aProposal, tour_stop_id aStop, tour_fix_decision aDecision) -> bool;
	/// \brief Whether any fix still waits for the author.
	[[nodiscard]] auto waiting(const tour_fix_proposal& aProposal) noexcept -> bool;

	/// "review.cpp:5-6 → review.cpp:6-7"; "new place review.cpp:6-7" for a
	/// stop that had none.
	[[nodiscard]] auto tour_fix_move_words(const tour_stop_fix& aFix) -> std::string;
	/// "The agent rewrote its explanation" or "Its explanation is kept".
	[[nodiscard]] auto tour_fix_text_words(const tour_stop_fix& aFix) -> std::string;
	/// Why a stop has no fix, as one sentence that says what to do instead.
	[[nodiscard]] auto tour_unplaced_words(const tour_unplaced_stop& aStop) -> std::string;
	/// The proposal's line over its rows: "The agent proposes new places for
	/// stops 2 and 3. Nothing changes until you accept."
	[[nodiscard]] auto tour_fix_summary(const tour_fix_proposal& aProposal) -> std::string;
	/// "Accept all 2".
	[[nodiscard]] auto tour_fix_accept_all_words(std::size_t aCount) -> std::string;
	[[nodiscard]] auto stable_name(tour_fix_refusal aRefusal) noexcept -> std::string_view;

	/// \brief [[BPR-2679]]. Removing a stop asks first; Shift skips the
	/// question (owner, 2026-12-18: "Delete should ask for confirmation,
	/// with Shift bypassing it; otherwise a stop is too easy to delete by
	/// accident").
	enum class tour_remove_gesture : std::uint8_t {
		/// Show the question; the stop stays until it is answered.
		ask,
		/// Remove now.
		at_once,
	};
	[[nodiscard]] constexpr auto decide_tour_remove(const bool aShiftHeld) noexcept -> tour_remove_gesture
	{
		return aShiftHeld ? tour_remove_gesture::at_once : tour_remove_gesture::ask;
	}
	/// \brief The question a remove asks, and its two answers.
	struct tour_remove_question
	{
		/// "Remove stop 3 “Ordering”?"
		std::string Question;
		/// What removing does and how to take it back.
		std::string Detail;
		/// "Remove stop 3".
		std::string Remove;
		/// "Keep stop".
		std::string Keep;
		auto        operator==(const tour_remove_question&) const -> bool = default;
	};
	/// \brief The question for stop `aStop`; nothing for a stop not in the
	/// tour or a tour that cannot be edited. `aUndo` is the platform's name
	/// for Undo's key.
	[[nodiscard]] auto plan_tour_remove_question(const review_tour& aTour, tour_stop_id aStop, std::string_view aUndo) -> std::optional<tour_remove_question>;
	/// \brief The trash's tooltip: what a click and a Shift-click do.
	[[nodiscard]] auto tour_remove_hint(bool aShiftHeld) noexcept -> std::string_view;

	/// \brief [[BPR-2679]]. Picking a stop's new lines in the code, as a
	/// mode the window says it is in. The owner, of [[BPR-2676]]'s Pick new
	/// lines: it landed on a plain diff with no idea what to do.
	struct tour_line_pick
	{
		tour_stop_id Stop;
		std::size_t  Number = 0U;
		/// "Picking new lines for stop 3 “Ordering”".
		std::string Heading;
		/// What to do, in one sentence.
		std::string Instruction;
		/// "It was at review.cpp:8, which is no longer in the file."; empty
		/// for a stop that had no place.
		std::string Was;
		/// What is selected now: "Selected: review.cpp:6-7", or what to do
		/// when nothing is.
		std::string Selected;
		/// "Use these lines for stop 3".
		std::string Use;
		/// Whether Use can be pressed: lines are selected in code that can
		/// take a stop.
		bool CanUse = false;
		/// Why Use is disabled; empty when it is not.
		std::string Why;
		/// "Cancel".
		std::string Cancel;
		auto        operator==(const tour_line_pick&) const -> bool = default;
	};
	/// \brief The mode's words for stop `aStop` of `aTour` with `aSelection`
	/// selected in the code in front (nothing when no line is). Nothing for a
	/// stop not in the tour or a tour that cannot be edited.
	[[nodiscard]] auto plan_tour_line_pick(const review_tour& aTour, tour_stop_id aStop, const std::optional<tour_code_destination>& aSelection) -> std::optional<tour_line_pick>;
} // namespace bpr::core

#endif
