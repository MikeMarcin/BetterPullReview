#ifndef BPR_CORE_REVIEW_TOUR_REPAIR_HPP
#define BPR_CORE_REVIEW_TOUR_REPAIR_HPP

#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/tour_agent_session.hpp"

namespace bpr::core {
	/// \brief Why this stop cannot join a pending review, independent of wording.
	enum class tour_destination_problem : std::uint8_t {
		none,
		historical_exact,
		historical_changed,
		historical_ambiguous,
		historical_missing,
		historical_unavailable,
		off_hunk,
		unchanged_file,
		operation_unavailable,
		incompatible_body,
		source_unavailable,
	};
	enum class tour_source_repair_kind : std::uint8_t { repin_head,
														nearest_hunk };
	/// \brief [[BPR-2462]]. Why a stop's source is not one GitHub can show,
	/// for a `source_unavailable` stop; `none` otherwise.
	enum class tour_source_gap : std::uint8_t {
		none,
		/// The stop has no lines.
		no_lines,
		/// The pull request's files at its current head have not been read,
		/// so nothing says its lines are there.
		files_unread,
		/// The lines are not in a file the pull request has at its current
		/// head, or run past that file's end.
		outside_pull_request,
		/// The lines are at an earlier head of the pull request, and their
		/// code was not kept.
		earlier_head,
		/// The lines are before the change, and their code was not read.
		unread,
	};

	/// \brief One stop's typed destination and available source edits. Ranges are
	/// zero-based, like the tour; provider hunks in tour_anchor_file are one-based.
	/// FileComment only reports an exactly qualified file operation; it grants no
	/// publication or staging authority. The host binds all observations to Head.
	struct tour_destination_repair
	{
		tour_stop_id                     Stop;
		std::size_t                      Number = 0U;
		std::string                      Title;
		tour_destination_plan            Destination;
		tour_destination_problem         Problem = tour_destination_problem::none;
		/// [[BPR-2462]]. For `source_unavailable`, why.
		tour_source_gap                  Gap = tour_source_gap::none;
		std::optional<tour_source_range> Repin;
		std::optional<tour_source_range> Relocation;
		bool                             FileComment                                              = false;
		auto                             operator==(const tour_destination_repair&) const -> bool = default;
	};

	/// \brief [[BPR-2462]]. Whether GitHub itself can show `aSource` in this
	/// pull request, and why not when it cannot. It can when its exact code
	/// was read (`aRead`: the source names a blob), or when its lines are head
	/// lines of a file the pull request has at the tour's current head, as
	/// GitHub listed the pull request's files (`aFiles`). The second is how a
	/// stop Draft Tour proposes stands: a head path and lines, checked against
	/// those files when proposed, with no bytes read on this computer. GitHub
	/// resolves the commit, path and lines itself, so no clone is needed.
	[[nodiscard]] auto tour_source_gap_of(const review_tour& aTour, const tour_code_destination& aSource, bool aRead, std::span<const tour_anchor_file> aFiles) -> tour_source_gap;
	/// \brief Observe a stop against the exact current-head provider hunks, then
	/// plan its destination and repairs. An observation for another source fails
	/// closed. Unknown patch evidence never supplies a relocation or an exact re-pin.
	[[nodiscard]] auto plan_tour_stop_repair(const review_tour& aTour, const tour_stop& aStop,
											 const tour_destination_observation& aObservation, std::span<const tour_anchor_file> aFiles) -> tour_destination_repair;
	/// \brief Report every stop that cannot join a native line/file pending
	/// review, in route order, including unresolved destinations. Observations
	/// correspond one-for-one to stops; absent/mismatched entries stay unavailable.
	[[nodiscard]] auto tour_destination_repairs(const review_tour&                            aTour,
												std::span<const tour_destination_observation> aObservations, std::span<const tour_anchor_file> aFiles) -> std::vector<tour_destination_repair>;
	[[nodiscard]] auto prepare_tour_file_comment(const review_tour&, tour_stop_id, const tour_destination_observation&, std::span<const tour_anchor_file>) -> std::optional<tour_command>;
	/// \brief Prepare one ordinary revision-bound restore edit, suitable for the
	/// tour host's existing undo/autosave lane. Recomputes the repair from current
	/// evidence. It preserves prose, identity and remote discussion; line-number
	/// references to moved lines require reaffirmation. Published tours/subjects
	/// are refused; their maintenance uses its separate plan. No remote effect occurs.
	[[nodiscard]] auto prepare_tour_source_repair(const review_tour& aTour, tour_stop_id aStop,
												  tour_source_repair_kind aKind, const tour_destination_observation& aObservation,
												  std::span<const tour_anchor_file> aFiles) -> std::optional<tour_command>;
}
#endif
