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
		/// \brief Runs `aTask` from a timer that a post starts, so the event
		/// loop first ends the current turn ([[BPR-NNNN]]) and then delivers
		/// the posted events, input and timers already due ([[BPR-2660]]).
		void post_after_input(std::function<void()> aTask) override;

	private:
		QObject Context;
	};
}

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_EVENT_LOOP_EXECUTOR_HPP
