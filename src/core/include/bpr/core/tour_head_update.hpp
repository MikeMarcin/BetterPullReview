#ifndef BPR_CORE_TOUR_HEAD_UPDATE_HPP
#define BPR_CORE_TOUR_HEAD_UPDATE_HPP

#include "bpr/core/review_tour.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2676]]. A tour after its pull request moved. The owner,
/// 2026-12-18: "Updating an already published tour after updating a PR is so
/// freaking janky that I want to give up."
///
/// One decision says where every stop stands against the pull request's
/// current head, which stops one press brings to that head, which need the
/// author, what the author may choose for each, and what keeps the tour from
/// being published, stop by stop and in words. The host reads the code both
/// heads have and hands the comparison to `map_tour_revision`; nothing here
/// reads a file or reaches GitHub.
namespace bpr::core {
	/// \brief Where one stop stands against the pull request's current head.
	enum class tour_stop_standing : std::uint8_t {
		/// Nothing to do: accepted where it is.
		current,
		/// Not published yet, and its code is byte-identical at the current
		/// head, at these or other lines. Update tour to the new head moves
		/// the stop there. A published stop with the same code is `current`:
		/// GitHub keeps its comment on that code itself.
		follows,
		/// Its code is at the current head and differs: the author decides.
		changed,
		/// Its lines can no longer be found at the current head, or could
		/// be several places: the author picks lines or drops the stop.
		gone,
		/// Its code is not compared with the current head yet.
		uncompared,
		/// Lines a reference in its text names changed or are gone.
		link_changed,
		/// Its text or its place was not accepted by the author.
		not_accepted,
		/// It has no title, no explanation or no lines.
		incomplete,
	};

	/// \brief What the author may do about one stop, in the order drawn.
	enum class tour_stop_choice : std::uint8_t {
		/// Keep the stop on the lines the comparison found at the current head.
		keep_here,
		/// Choose its lines in the code at the current head.
		pick_lines,
		/// Take the stop out of the tour. A published stop's comment and its
		/// discussion stay on GitHub.
		drop,
		/// Accept the stop as it reads now.
		accept,
		/// Open the stop to write what it lacks.
		edit,
	};

	struct tour_stop_update
	{
		tour_stop_id       Stop;
		std::size_t        Number = 0U;
		std::string        Title;
		tour_stop_standing Standing = tour_stop_standing::current;
		/// Where the stop stands now.
		std::optional<tour_code_destination> From;
		/// Where the comparison found its code at the current head.
		std::optional<tour_code_destination> To;
		/// For `link_changed`, the reference as written.
		std::string Reference;
		/// The reference's lines are gone rather than changed.
		bool                          ReferenceGone = false;
		std::vector<tour_stop_choice> Choices;
		auto                          operator==(const tour_stop_update&) const -> bool = default;
	};

	/// \brief The tour against the pull request's current head.
	struct tour_head_update
	{
		/// A stop still stands at an earlier head of the pull request.
		bool           Moved = false;
		git_commit_oid Earlier, Current;
		/// Every stop that is not `current`, in route order.
		std::vector<tour_stop_update> Stops;
		/// Stops one press brings to the current head, and how many of them
		/// change their line numbers.
		std::size_t Following = 0U, Shifted = 0U;
		/// Published stops whose code is the same at the current head. They
		/// need nothing and are not in `Stops`.
		std::size_t Carried = 0U;
		/// Stops the author must decide: changed or gone.
		std::size_t Deciding = 0U;
		/// Stops not compared with the current head yet.
		std::size_t Uncompared                                        = 0U;
		auto        operator==(const tour_head_update&) const -> bool = default;
	};

	/// \brief Decides every stop's standing from its mapping onto the
	/// current head and from what the author accepted.
	[[nodiscard]] auto plan_tour_head_update(const review_tour& aTour) -> tour_head_update;

	/// \brief Update tour to the new head: every unpublished stop whose code
	/// is byte-identical at the current head stands there afterwards,
	/// accepted as it was. One ordinary revision-bound edit Undo takes back;
	/// nothing when no stop follows.
	[[nodiscard]] auto prepare_tour_follow_head(const review_tour& aTour) -> std::optional<tour_command>;

	/// \brief Keep at its new place: the stop goes on the lines the
	/// comparison found at the current head, and is accepted there with
	/// `aFiles` (the pull request's changed paths) when a press can accept
	/// it. A published stop is then published again on those lines, linked
	/// with its earlier comment, which stays.
	[[nodiscard]] auto prepare_tour_keep_here(const review_tour& aTour, tour_stop_id aStop, std::span<const std::string> aFiles) -> std::optional<tour_command>;

	/// \brief What keeps the tour from being published, by stop.
	struct tour_publish_blocker
	{
		/// Invalid for a blocker of the whole tour.
		tour_stop_id       Stop;
		std::size_t        Number = 0U;
		std::string        Title;
		tour_stop_standing Standing = tour_stop_standing::current;
		/// What to do about it, as one sentence.
		std::string Words;
		auto        operator==(const tour_publish_blocker&) const -> bool = default;
	};
	struct tour_publish_blockers
	{
		std::vector<tour_publish_blocker> Stops;
		/// What keeps the whole tour from being published, whatever its
		/// stops say: read-only, changed on GitHub, no stop. Empty when nothing.
		std::string Tour;
		/// One sentence naming what blocks: `Tour`, or every blocking stop.
		/// Empty when nothing blocks.
		std::string Summary;
		/// The first blocking stop, to jump to; invalid when none.
		tour_stop_id First;
		auto         operator==(const tour_publish_blockers&) const -> bool = default;
	};
	[[nodiscard]] auto decide_tour_publish_blockers(const review_tour& aTour) -> tour_publish_blockers;

	/// \brief The words of the surface, decided once for the window and the
	/// command line.
	/// `path:first-last`, one-based; `path:line` for one line.
	[[nodiscard]] auto tour_place_words(const tour_code_destination& aPlace) -> std::string;
	/// "Stop 2", "Stops 2 and 3", "Stops 2, 3 and 5".
	[[nodiscard]] auto tour_stops_words(std::span<const std::size_t> aNumbers) -> std::string;
	/// The notice's title: "The pull request moved since this tour was published".
	[[nodiscard]] auto tour_head_update_title(const review_tour& aTour, const tour_head_update& aUpdate) -> std::string;
	/// The notice's line under it: what one press does and what is left.
	[[nodiscard]] auto tour_head_update_detail(const tour_head_update& aUpdate) -> std::string;
	/// "Update tour to the new head".
	[[nodiscard]] auto tour_follow_head_words() noexcept -> std::string_view;
	/// One stop's state: "Its code changed in the push".
	[[nodiscard]] auto tour_stop_standing_words(const tour_stop_update& aStop) -> std::string;
	/// "review.cpp:5-6 → review.cpp:6-7", "review.cpp:8 → no longer in the
	/// file", "review.cpp:5-6, the same lines at the new head".
	[[nodiscard]] auto tour_stop_move_words(const tour_stop_update& aStop) -> std::string;
	[[nodiscard]] auto tour_stop_choice_words(tour_stop_choice aChoice) noexcept -> std::string_view;
	/// Keep's name for this stop: "Keep at its new place", or "Keep on these
	/// lines" when its changed code is on the lines it was on.
	[[nodiscard]] auto tour_stop_keep_words(const tour_stop_update& aStop) noexcept -> std::string_view;
	/// What a choice does, for its tooltip.
	[[nodiscard]] auto tour_stop_choice_detail(tour_stop_choice aChoice, bool aPublished) noexcept -> std::string_view;
	[[nodiscard]] auto stable_name(tour_stop_standing aStanding) noexcept -> std::string_view;
	[[nodiscard]] auto stable_name(tour_stop_choice aChoice) noexcept -> std::string_view;
} // namespace bpr::core

#endif
