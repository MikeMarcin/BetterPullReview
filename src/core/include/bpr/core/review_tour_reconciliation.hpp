#ifndef BPR_CORE_REVIEW_TOUR_RECONCILIATION_HPP
#define BPR_CORE_REVIEW_TOUR_RECONCILIATION_HPP
#include "bpr/core/model.hpp"
#include "bpr/core/review_tour.hpp"
#include <cstdint>
#include <optional>
namespace bpr::core {
	/// Exact equality or two disjoint contiguous byte edits; overlapping edits remain unresolved.
	[[nodiscard]] auto merge_tour_text(std::string_view, std::string_view, std::string_view) -> std::optional<std::string>;
	/// Reconcile only the same observed root/owner. Missing/partial observations never delete local work.
	[[nodiscard]] auto reconcile_tour(const review_tour&, const review_tour&) -> review_tour;
	/// Explicit choice applies one retained version against its observed remote baseline.
	[[nodiscard]] auto resolve_tour_conflict(const review_tour&, std::size_t, bool aUseRemote) -> std::optional<review_tour>;

	/// \brief [[BPR-2339]]. The app's own publication of one owner's tour
	/// bounds which of its pull request reads may observe the tour: every read
	/// requested at or before `Through` began before the publication.
	struct tour_publication_fence
	{
		tour_owner         Owner;
		request_generation Through;
		auto               operator==(const tour_publication_fence&) const -> bool = default;
	};
	/// \brief What a landed pull request read is to the tour.
	enum class tour_read_standing : std::uint8_t {
		/// Requested after every publication of this owner's tour: its head
		/// and published tour are observations.
		current,
		/// Requested before the app's own publication: its head and comments
		/// may predate what was published, so it neither moves the observed
		/// head nor reconciles. The reread the publication owes observes both.
		stale,
	};
	/// \brief The fence a publication of \p aOwner's tour leaves once every
	/// read issued through \p aIssued began before it. A later publication of
	/// the same owner never lowers it; another owner's replaces it.
	[[nodiscard]] auto fence_tour_publication(const std::optional<tour_publication_fence>& aPrior, const tour_owner& aOwner, request_generation aIssued) -> tour_publication_fence;
	/// \brief Stale when \p aOwner's read \p aRead was requested at or before
	/// the fence of that owner's publication; current otherwise.
	[[nodiscard]] auto decide_tour_read(const std::optional<tour_publication_fence>& aFence, const tour_owner& aOwner, request_generation aRead) noexcept -> tour_read_standing;
}
#endif
