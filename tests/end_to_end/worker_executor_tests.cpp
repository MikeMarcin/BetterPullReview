#include "bpr/app/worker_executor.hpp"
#include "bpr/qt/event_loop_executor.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QTimer>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <future>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {
	[[noreturn]] void fail(const std::string_view aMessage)
	{
		std::cerr << "FAILED: " << aMessage << '\n';
		std::exit(EXIT_FAILURE);
	}

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			fail(aMessage);
		}
	}

	void test_fifo_drain_and_failure_containment()
	{
		bpr::app::worker_executor executor;
		auto                      order      = std::vector<int>{ };
		auto                      orderMutex = std::mutex{ };
		auto                      completed  = std::promise<void>{ };
		auto                      future     = completed.get_future();

		executor.post(
			[&order, &orderMutex] {
				const std::scoped_lock lock{ orderMutex };
				order.push_back(1);
			});
		executor.post([] { throw std::runtime_error{ "synthetic effect failure" }; });
		executor.post(
			[&order, &orderMutex, &completed] {
				{
					const std::scoped_lock lock{ orderMutex };
					order.push_back(2);
				}
				completed.set_value();
			});

		expect(
			future.wait_for(std::chrono::seconds{ 5 })
				== std::future_status::ready,
			"worker reaches the terminal task");
		executor.close_and_drain();
		expect(order == std::vector{ 1, 2 } && executor.idle()
				   && !executor.accepting(),
			   "worker preserves FIFO around an isolated task failure");

		auto rejected = false;
		try {
			executor.post([] { });
		} catch (const std::runtime_error&) {
			rejected = true;
		}
		expect(rejected, "closed worker rejects new effects");
		executor.close_and_drain();
	}

	void test_destructor_drains_accepted_work()
	{
		auto calls = std::atomic<std::size_t>{ 0U };
		{
			bpr::app::worker_executor executor;
			for (auto index = 0U; index < 256U; ++index) {
				executor.post([&calls] { calls.fetch_add(1U); });
			}
		}
		expect(calls.load() == 256U,
			   "destruction executes every accepted effect exactly once");
	}

	void test_tasks_run_on_the_owned_worker()
	{
		bpr::app::worker_executor executor;
		auto                      workerThread  = std::promise<std::thread::id>{ };
		auto                      completed     = workerThread.get_future();
		const auto                callingThread = std::this_thread::get_id();

		executor.post(
			[&workerThread] {
				workerThread.set_value(std::this_thread::get_id());
			});
		expect(
			completed.wait_for(std::chrono::seconds{ 5 })
				== std::future_status::ready,
			"worker publishes its execution identity");
		expect(
			completed.get() != callingThread,
			"accepted effects execute on the owned worker, not the caller");
	}

	/// [[BPR-2660]]. The event-loop lane's deferral runs after the timers
	/// already due when it was queued, so a reviewer's input and the paint
	/// they wait for get a turn first; it never runs inline.
	void test_event_loop_lane_defers_after_due_timers()
	{
		auto                         name      = std::string{ "worker_executor_tests" };
		auto                         arguments = std::array<char*, 2>{ name.data(), nullptr };
		auto                         argc      = 1;
		QCoreApplication             application{ argc, arguments.data() };
		bpr::qt::event_loop_executor lane;
		std::vector<std::string>     order;
		QTimer                       due;
		due.setSingleShot(true);
		due.setTimerType(Qt::PreciseTimer);
		QObject::connect(&due, &QTimer::timeout, [&order] { order.emplace_back("due timer"); });
		lane.post([&] {
			due.start(0);
			lane.post_after_input([&order] { order.emplace_back("after input"); });
			expect(order.empty(), "a deferral is never run inline");
			lane.post([&order] { order.emplace_back("posted"); });
		});
		QElapsedTimer clock;
		clock.start();
		while (order.size() < 3U && clock.elapsed() < 10'000) {
			QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
		}
		expect(order.size() == 3U, "the posted task, the due timer and the deferral all run");
		const auto position = [&order](const std::string_view aName) {
			return std::ranges::find(order, aName) - order.begin();
		};
		expect(position("due timer") < position("after input"), "the deferral runs after the timer that was already due");

		// [[BPR-2661]]. A deferral queued in a long turn waits for the pass
		// that turn ran in to return, even once a timer started then would
		// be due: the caller of that pass stands in for the reviewer.
		auto queued   = false;
		auto deferred = false;
		lane.post([&] {
			lane.post_after_input([&deferred] { deferred = true; });
			queued = true;
			// A long turn, not a wait: it holds the pass busy past the 1 ms timer.
			QElapsedTimer turn;
			turn.start();
			while (turn.elapsed() < 20) {
			}
		});
		clock.restart();
		while (!queued && clock.elapsed() < 10'000) {
			QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
		}
		expect(queued && !deferred, "the deferral does not run in the pass that queued it");
		while (!deferred && clock.elapsed() < 10'000) {
			QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
		}
		expect(deferred, "the deferral runs in a later pass");

		// [[BPR-NNNN]]. And not in the pass after it either: that pass is the
		// input's and the due timers'. Counted in `processEvents` calls, one
		// pass each, as a course's state wait spins them.
		auto queuedIn   = 0;
		auto deferredIn = 0;
		auto pass       = 0;
		lane.post([&] {
			queuedIn = pass;
			lane.post_after_input([&] { deferredIn = pass; });
		});
		while (deferredIn == 0 && pass < 10'000) {
			++pass;
			QCoreApplication::processEvents();
		}
		expect(queuedIn > 0 && deferredIn >= queuedIn + 2, "the deferral runs no sooner than the second pass after the one that queued it");
	}
}

auto main() -> int
{
	test_fifo_drain_and_failure_containment();
	test_destructor_drains_accepted_work();
	test_tasks_run_on_the_owned_worker();
	test_event_loop_lane_defers_after_due_timers();
	std::cout << "worker-executor-tests:pass\n";
	return EXIT_SUCCESS;
}
