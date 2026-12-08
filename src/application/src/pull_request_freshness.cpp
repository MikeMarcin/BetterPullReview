#include "bpr/application/pull_request_freshness.hpp"

#include <cstdint>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace bpr::application {
	auto freshness_state_of(const github_pull_request_state aState, const bool aDraft) -> std::string
	{
		switch (aState) {
		case github_pull_request_state::merged: return "merged";
		case github_pull_request_state::closed: return "closed";
		case github_pull_request_state::open:   return aDraft ? "draft" : "open";
		}
		return { };
	}

	auto freshness_check_state_of(const github_check_status aStatus, const github_check_conclusion aConclusion) -> std::string
	{
		auto state = std::string{ };
		switch (aStatus) {
		case github_check_status::uninitialized: break;
		case github_check_status::queued:        state = "queued"; break;
		case github_check_status::in_progress:   state = "in_progress"; break;
		case github_check_status::completed:     state = "completed"; break;
		case github_check_status::waiting:       state = "waiting"; break;
		case github_check_status::requested:     state = "requested"; break;
		case github_check_status::pending:       state = "pending"; break;
		}
		state += '/';
		switch (aConclusion) {
		case github_check_conclusion::uninitialized:
		case github_check_conclusion::none:            break;
		case github_check_conclusion::success:         state += "success"; break;
		case github_check_conclusion::failure:         state += "failure"; break;
		case github_check_conclusion::neutral:         state += "neutral"; break;
		case github_check_conclusion::cancelled:       state += "cancelled"; break;
		case github_check_conclusion::skipped:         state += "skipped"; break;
		case github_check_conclusion::timed_out:       state += "timed_out"; break;
		case github_check_conclusion::action_required: state += "action_required"; break;
		case github_check_conclusion::stale:           state += "stale"; break;
		}
		return state;
	}

	auto freshness_stamp_of(const github_pull_request_snapshot& aSnapshot) -> core::pull_request_stamp
	{
		const auto& pull  = aSnapshot.PullRequest;
		auto        stamp = core::pull_request_stamp{
			.UpdatedAt = pull.UpdatedAt,
			.Head      = std::string{ pull.HeadOid.value() },
			.State     = freshness_state_of(pull.State, pull.Draft),
		};
		if (aSnapshot.ReviewThreadsAvailability == github_collection_availability::available
			&& aSnapshot.ReviewThreads.size() <= std::numeric_limits<std::uint32_t>::max()) {
			auto threads = std::vector<core::freshness_thread>{ };
			threads.reserve(aSnapshot.ReviewThreads.size());
			for (const auto& thread : aSnapshot.ReviewThreads) {
				threads.push_back(core::freshness_thread{ .Thread = std::string{ thread.Thread.value() }, .Resolved = thread.Resolved, .Comments = static_cast<std::uint32_t>(thread.Comments.size()) });
			}
			stamp.ThreadTotal = static_cast<std::uint32_t>(threads.size());
			stamp.Threads     = std::move(threads);
		}
		const auto checks = [&aSnapshot](const github_check_source aSource) {
			auto found = std::vector<core::freshness_check>{ };
			for (const auto& check : aSnapshot.Checks) {
				if (check.Source == aSource) {
					found.push_back(core::freshness_check{ .Check = std::string{ check.Check.value() }, .State = aSource == github_check_source::check_run ? freshness_check_state_of(check.Status, check.Conclusion) : std::string{ } });
				}
			}
			return found;
		};
		if (aSnapshot.ChecksAvailability == github_collection_availability::available) {
			stamp.CheckRuns = checks(github_check_source::check_run);
		}
		if (aSnapshot.StatusesAvailability == github_collection_availability::available) {
			stamp.Statuses = checks(github_check_source::commit_status);
		}
		return stamp;
	}
}
