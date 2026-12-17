#ifndef BPR_SRC_APP_SRC_GITHUB_APPLICATION_OBSERVED_COMPLETION_LANE_HPP
#define BPR_SRC_APP_SRC_GITHUB_APPLICATION_OBSERVED_COMPLETION_LANE_HPP

#if defined(BPR_BUILD_TESTING)
	#include "bpr/application/port.hpp"
	#include "bpr/qt/event_loop_executor.hpp"
	#include "test_jitter.hpp"

	#include <atomic>
	#include <cstddef>
	#include <functional>
	#include <memory>
	#include <utility>

namespace bpr::app {
	/// \brief A tests-on profile's serialized completion lane.
	/// \details RFC-BPR-0136 ([[BPR-2535]], [[BPR-2537]]). The same Qt event
	/// loop lane a tests-off profile has, which also counts the tasks posted
	/// and not yet run, so a course can wait for the application hosts to be
	/// idle, and, when jitter is on, delays a completion an effect lane posts
	/// before it reaches the lane. A task's count is released after it ran, so
	/// effects it posted are already visible on their own lanes.
	class observed_completion_lane final : public application::decision_executor
	{
	public:
		void post(std::function<void()> aTask) override
		{
			test_jitter::delay(test_jitter::point::completion);
			Outstanding->fetch_add(1U);
			Lane.post([outstanding = Outstanding, task = std::move(aTask)]() mutable {
				struct release
				{
					std::atomic<std::size_t>& Count;
					~release() { Count.fetch_sub(1U); }
				} const released{ *outstanding };
				task();
			});
		}

		/// \brief As `post`, through the lane's own deferral ([[BPR-NNNN]]).
		void post_after_input(std::function<void()> aTask) override
		{
			test_jitter::delay(test_jitter::point::completion);
			Outstanding->fetch_add(1U);
			Lane.post_after_input([outstanding = Outstanding, task = std::move(aTask)]() mutable {
				struct release
				{
					std::atomic<std::size_t>& Count;
					~release() { Count.fetch_sub(1U); }
				} const released{ *outstanding };
				task();
			});
		}

		/// \brief Tasks posted and not yet run.
		[[nodiscard]] auto outstanding() const noexcept -> std::size_t { return Outstanding->load(); }

	private:
		std::shared_ptr<std::atomic<std::size_t>> Outstanding = std::make_shared<std::atomic<std::size_t>>(0U);
		qt::event_loop_executor                   Lane;
	};
} // namespace bpr::app
#endif

#endif // BPR_SRC_APP_SRC_GITHUB_APPLICATION_OBSERVED_COMPLETION_LANE_HPP
