#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_QUEUE_FACTS_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_QUEUE_FACTS_HPP
#include "bpr/application/github_read_model.hpp"
#include "bpr/core/review_queue_attention.hpp"
namespace bpr::application {
	/// \brief Projects bounded provider observations to inert Home metadata.
	[[nodiscard]] auto queue_waiting_for(const github_pull_request_snapshot& aSnapshot) -> core::queue_waiting_facts;
	/// \brief [[BPR-2466]]. Whether a current (not stale) read of the review
	/// requests names the viewer as a user; a team request never does.
	[[nodiscard]] auto requests_viewer_directly(const github_pull_request_snapshot& aSnapshot) noexcept -> bool;
	/// \brief Merges only observed fields, preserving last-known facts on unavailable reads.
	void merge_queue_waiting(core::queue_waiting_facts& aRetained, const core::queue_waiting_facts& aRead);
	/// \brief [[BPR-1407]]. Keeps each retained change fact the read did not report.
	void merge_queue_change(core::queue_change_facts& aRetained, const core::queue_change_facts& aRead);
	/// \brief Versioned bounded private-store representation; malformed input is refused.
	[[nodiscard]] auto encode_queue_facts(const core::queue_item_facts& aFacts) -> std::optional<std::string>;
	[[nodiscard]] auto decode_queue_facts(std::string_view aBytes) -> std::optional<core::queue_item_facts>;
}
#endif
