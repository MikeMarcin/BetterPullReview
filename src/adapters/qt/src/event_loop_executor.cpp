#include "bpr/qt/event_loop_executor.hpp"

#include <QMetaObject>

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
		// [[BPR-2660]], [[BPR-2661]], [[BPR-NNNN]]. Two posts, no timer.
		//
		// Qt never delivers a post in the pass that posted it, on any
		// platform: each pass sends only the posts queued before it began.
		// The first post therefore ends the pass that queued the deferral,
		// and the second gives the next pass whole to the input, timers and
		// painting already due, so the task runs in the pass after that.
		//
		// A timer gave no such pass on every dispatcher. Cocoa fires a timer
		// that came due during a long turn in the same pass, and Windows
		// delivers a precise timer as an event its multimedia timer thread
		// posts, sent ahead of that pass's input and coarse timers. Posted
		// events are Qt's own queue, delivered the same way everywhere.
		QMetaObject::invokeMethod(
			&Context,
			[context = &Context, task = std::move(aTask)]() mutable {
				QMetaObject::invokeMethod(context, [deferred = std::move(task)]() mutable { deferred(); }, Qt::QueuedConnection);
			},
			Qt::QueuedConnection);
	}
}
