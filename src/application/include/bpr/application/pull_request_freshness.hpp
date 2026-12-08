#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_PULL_REQUEST_FRESHNESS_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_PULL_REQUEST_FRESHNESS_HPP

/// \file
/// \brief [[BPR-2316]]. The freshness stamp of what an accepted read showed.

#include "bpr/application/github_read_model.hpp"
#include "bpr/core/refresh_feedback.hpp"

#include <string>

namespace bpr::application {
	/// \brief The state word the stamp compares: `open`, `draft`, `closed` or `merged`.
	[[nodiscard]] auto freshness_state_of(github_pull_request_state aState, bool aDraft) -> std::string;

	/// \brief A check run's state as the stamp compares it: its status and
	/// conclusion in GitHub's words, lower case, as `status/conclusion` (an
	/// empty conclusion while it runs).
	[[nodiscard]] auto freshness_check_state_of(github_check_status aStatus, github_check_conclusion aConclusion) -> std::string;

	/// \brief The stamp of what `aSnapshot` shows: its update time, head and
	/// state; its threads when they were read; its check runs and its commit
	/// statuses, each when it was read.
	/// \details The baseline is the accepted read itself, never an earlier
	/// probe, so the first return after an open compares against what was
	/// shown. A change that lands while the read runs is seen as a change.
	[[nodiscard]] auto freshness_stamp_of(const github_pull_request_snapshot& aSnapshot) -> core::pull_request_stamp;
}

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_PULL_REQUEST_FRESHNESS_HPP
