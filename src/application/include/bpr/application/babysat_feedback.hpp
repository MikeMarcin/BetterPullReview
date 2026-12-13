#ifndef BPR_APPLICATION_BABYSAT_FEEDBACK_HPP
#define BPR_APPLICATION_BABYSAT_FEEDBACK_HPP
#include "bpr/application/pull_request_overview.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/local_draft_tour.hpp"
namespace bpr::application {
	class local_draft_store;
	/// [[BPR-2563]]. A press and a prepared evaluation read the same
	/// threads, reviews and check requirements.
	[[nodiscard]] auto feedback_threads_of(const github_pull_request_snapshot& aSnapshot) -> std::vector<core::feedback_thread_input>;
	[[nodiscard]] auto feedback_source_of(const github_pull_request_snapshot& aSnapshot, std::string aHost, const pull_request_overview_projection* aOverview) -> core::feedback_source;
	struct babysat_feedback_question
	{
		core::local_request             Request;
		core::babysat_prepared_feedback Binding;
	};
	/// Composes the fresh Evaluate feedback question on the effect lane
	/// from the private candidate. Never reads the live worktree.
	[[nodiscard]] auto prepare_babysat_feedback(local_draft_store& aStore, const core::pull_request_ref& aRef, const core::feedback_source& aSource, std::string aInstructions, std::string aVersion) -> std::optional<babysat_feedback_question>;
}
#endif
