#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_EVENT_LOOP_EXECUTOR_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_EVENT_LOOP_EXECUTOR_HPP

#include "bpr/application/port.hpp"

#include <QObject>

namespace bpr::qt {
	/// \brief Provides the event loop executor contract.
	class event_loop_executor final : public application::decision_executor
	{
	public:
		void post(std::function<void()> aTask) override;
		/// \brief Runs `aTask` from a post that a post queues, so the event
		/// loop first ends the current pass ([[BPR-2661]]) and then gives a
		/// whole pass to the input, timers and painting already due
		/// ([[BPR-2660]]), the same way on every platform ([[BPR-2667]]).
		void post_after_input(std::function<void()> aTask) override;

	private:
		QObject Context;
	};
}

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_EVENT_LOOP_EXECUTOR_HPP
