#include "bpr/qt/event_loop_executor.hpp"

#include <QMetaObject>
#include <QTimer>

#include <chrono>
#include <utility>

namespace bpr::qt {
	void event_loop_executor::post(std::function<void()> aTask)
	{
		QMetaObject::invokeMethod(
			&Context,
			[task = std::move(aTask)]() mutable { task(); },
			Qt::QueuedConnection);
	}

	void event_loop_executor::post_after_input(std::function<void()> aTask)
	{
		// [[BPR-2660]]. Not a zero timeout: Qt delivers a zero single shot as
		// a posted event, which runs beside the posts already queued. A
		// timer is delivered after them, and after the timers already due,
		// by every platform's event dispatcher; one millisecond is the least
		// a timer can wait.
		QTimer::singleShot(std::chrono::milliseconds{ 1 }, Qt::PreciseTimer, &Context, [task = std::move(aTask)]() mutable { task(); });
	}
}
