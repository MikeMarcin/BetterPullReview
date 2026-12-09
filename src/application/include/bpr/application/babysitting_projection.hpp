#ifndef BPR_APPLICATION_BABYSITTING_PROJECTION_HPP
#define BPR_APPLICATION_BABYSITTING_PROJECTION_HPP

#include "bpr/core/babysitting.hpp"

#include <compare>
#include <cstdint>
#include <optional>
#include <string>

/// \file
/// \brief RFC-BPR-0138 ([[BPR-2553]]). What a window shows of babysitting and
/// the gestures it sends back: no host, provider or Qt type.
namespace bpr::application {
	/// \brief RFC-BPR-0138 ([[BPR-2553]]). What a window shows of the
	/// profile's babysitting: the state, and while the rate floor holds reads
	/// back, when it lifts.
	struct babysitting_projection
	{
		core::babysitting_state     State;
		std::optional<std::int64_t> RateFloorUntil;

		auto operator<=>(const babysitting_projection&) const = default;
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
		/// RFC-BPR-0140 ([[BPR-2559]]). Show as new on a reviewed row.
		show_as_new,
		/// The setting that babysits every pull request I review.
		babysit_reviewed,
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

		auto operator<=>(const babysitting_intent&) const = default;
	};

} // namespace bpr::application

#endif
