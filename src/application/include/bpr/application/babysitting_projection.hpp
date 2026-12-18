#ifndef BPR_APPLICATION_BABYSITTING_PROJECTION_HPP
#define BPR_APPLICATION_BABYSITTING_PROJECTION_HPP

#include "bpr/core/babysat_status.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/babysitting_preparation.hpp"

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

/// \file
/// \brief RFC-BPR-0138 ([[BPR-2553]]). What a window shows of babysitting and
/// the gestures it sends back: no host, provider or Qt type.
namespace bpr::application {
	/// \brief RFC-BPR-0144 ([[BPR-2567]]). The last accepted read of one
	/// babysat pull request since the application started: the facts its
	/// status is assembled from.
	struct babysat_last_read
	{
		core::pull_request_ref Ref;
		core::babysat_read     Read;

		auto operator<=>(const babysat_last_read&) const = default;
	};

	/// \brief RFC-BPR-0138 ([[BPR-2553]]). What a window shows of the
	/// profile's babysitting: the state, and while the rate floor holds reads
	/// back, when it lifts.
	struct babysitting_projection
	{
		core::babysitting_state     State;
		std::optional<std::int64_t> RateFloorUntil;
		/// RFC-BPR-0141 ([[BPR-2561]]). The agent preparation runs would use;
		/// none while no agent is set up.
		std::optional<core::babysat_preparation_agent> Agent;
		/// RFC-BPR-0144 ([[BPR-2567]]). The last read of each babysat pull
		/// request, sorted by reference; none before its first.
		std::vector<babysat_last_read> Reads;
		/// The pull request whose pressed write is being read for or sent.
		std::optional<core::pull_request_ref> Pressing;

		/// Current responses come from Address feedback. They never grant an action.
		std::vector<core::babysat_workflow> Workflows;
		auto                                operator<=>(const babysitting_projection&) const = default;
	};

	/// \brief RFC-BPR-0138 ([[BPR-2553]]). A window's babysitting gesture.
	enum class babysitting_gesture : std::uint8_t {
		/// Babysit: the pull request must be open and mine.
		start,
		/// Stop babysitting.
		stop,
		/// Pause babysitting, for the whole profile.
		pause,
		resume,
		/// I opened the pull request or its log.
		look,
		/// Babysitting Options… for one babysat pull request.
		options,
		/// The Settings defaults new babysitting takes.
		defaults,
		/// RFC-BPR-0141 ([[BPR-2561]]). What preparation starts was said at the
		/// profile's first Babysit.
		stated,
		/// Discard one prepared answer.
		discard,
		/// The Settings budget.
		budget,
		/// RFC-BPR-0144 ([[BPR-2567]]). Check now: read the pull requests at once.
		check_now,
		/// A pressed Rerun, Merge the base in or Ask again: `Act`.
		press,
		/// RFC-BPR-0140 ([[BPR-2559]]). Show as new on a reviewed row.
		show_as_new,
		/// The setting that babysits every pull request I review.
		babysit_reviewed,
		workflow,
		/// Remove from Babysitting: an ended pull request's line and its log.
		remove,
	};

	struct babysitting_intent
	{
		babysitting_gesture    Gesture = babysitting_gesture::start;
		core::pull_request_ref Ref;
		/// For `start`: what the window knows of the pull request.
		bool Authored = false;
		bool Open     = false;
		/// For `start`: I submitted a review on it (RFC-BPR-0140). For
		/// `babysit_reviewed`: the setting's new value.
		bool Reviewed = false;
		/// For `start` and `look`: the title Home shows, for the Babysitting
		/// section and the notification's title.
		std::string Title;
		/// For `options` and `defaults`.
		core::babysat_options Options;
		/// For `discard`: the run whose answer is discarded.
		std::uint64_t Run = 0U;
		/// For `budget`.
		core::babysat_preparation_budget Budget;
		/// For `press`: the write the status's button sends.
		std::optional<core::babysat_act> Act;

		std::optional<core::babysat_workflow> Workflow;
		bool                                  Looking                                      = false;
		auto                                  operator<=>(const babysitting_intent&) const = default;
	};

} // namespace bpr::application

#endif
