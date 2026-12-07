#ifndef BPR_TESTS_SUPPORT_WAIT_FOR_STATE_HPP
#define BPR_TESTS_SUPPORT_WAIT_FOR_STATE_HPP

/// \file
/// \brief The one wait a test uses: on state, never on time.
///
/// \details RFC-BPR-0136 ([[BPR-2535]]). After a UI action a course asserts or
/// touches shared state (a store file, a lock, another window) only behind a
/// state wait. `wait_for_state` spins the Qt event loop until its condition
/// holds. At its ceiling it runs `diagnose` and fails, naming `what`, the
/// ceiling and the time scale.
///
/// The ceiling bounds a hang; it is not a speed requirement. It defaults to
/// 60 s and is multiplied by `BPR_TEST_TIME_SCALE` (default 1; a scale below 1
/// is read as 1, so the scale never shortens a wait). A slow host, or the
/// `hostile` profile, raises the scale rather than editing ceilings.
///
/// This header is the one place in `tests/` a short fixed sleep may pace a
/// wait (`scripts/verify_test_waits.py` exempts it): the condition is what
/// ends the wait, and the 1 ms pause only keeps the spin off the CPU.

#include "test_expectation.hpp"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QThread>
#include <QtGlobal>

#include <algorithm>
#include <chrono>
#include <functional>
#include <string>
#include <string_view>

namespace bpr::tests {
	/// \brief How long a state wait may take when its caller names no ceiling.
	inline constexpr auto default_state_ceiling = std::chrono::milliseconds{ 60'000 };

	/// \brief `BPR_TEST_TIME_SCALE`, read once; never below 1.
	[[nodiscard]] inline auto time_scale() -> double
	{
		static const auto scale = [] {
			auto       parsed = false;
			const auto value  = qEnvironmentVariable("BPR_TEST_TIME_SCALE").toDouble(&parsed);
			return parsed && value > 1.0 ? value : 1.0;
		}();
		return scale;
	}

	/// \brief `aCeiling` multiplied by the time scale.
	[[nodiscard]] inline auto scaled(const std::chrono::milliseconds aCeiling) -> std::chrono::milliseconds
	{
		return std::chrono::milliseconds{ static_cast<std::chrono::milliseconds::rep>(static_cast<double>(aCeiling.count()) * time_scale()) };
	}

	/// \brief A fixture's start-up or process wait (`QProcess::waitForStarted`,
	/// `waitForFinished`, ...) in milliseconds, multiplied by the time scale
	/// ([[BPR-2538]]): a slow host raises the scale rather than the constant.
	[[nodiscard]] inline auto scaled_ms(const int aMilliseconds) -> int
	{
		return static_cast<int>(std::min<double>(static_cast<double>(aMilliseconds) * time_scale(), 2'000'000'000.0));
	}

	/// \brief Spins the event loop until `aCondition` holds; at the scaled
	/// ceiling runs `aDiagnose` and fails naming `aWhat`.
	inline void wait_for_state(const std::function<bool()>& aCondition, const std::string_view aWhat, const std::function<void()>& aDiagnose,
							   const std::chrono::milliseconds aCeiling = default_state_ceiling)
	{
		const auto bound = scaled(aCeiling);
		auto       timer = QElapsedTimer{ };
		timer.start();
		while (!aCondition()) {
			if (timer.elapsed() >= bound.count()) {
				// One more look: the last turn may have been the one that settled it.
				QCoreApplication::processEvents();
				if (aCondition()) {
					return;
				}
				if (aDiagnose) {
					aDiagnose();
				}
				fail(std::string{ aWhat } + " (state wait expired after " + std::to_string(bound.count()) + " ms; BPR_TEST_TIME_SCALE "
					 + std::to_string(time_scale()) + ")");
			}
			QCoreApplication::processEvents();
			QThread::msleep(1);
		}
	}

	/// \brief `wait_for_state` with no diagnosis.
	inline void wait_for_state(const std::function<bool()>& aCondition, const std::string_view aWhat,
							   const std::chrono::milliseconds aCeiling = default_state_ceiling)
	{
		wait_for_state(aCondition, aWhat, std::function<void()>{ }, aCeiling);
	}

	/// \brief `wait_for_state` with a ceiling in milliseconds.
	inline void wait_for_state(const std::function<bool()>& aCondition, const std::string_view aWhat, const std::function<void()>& aDiagnose,
							   const int aCeilingMs)
	{
		wait_for_state(aCondition, aWhat, aDiagnose, std::chrono::milliseconds{ aCeilingMs });
	}

	/// \brief `wait_for_state` with no diagnosis and a ceiling in milliseconds.
	inline void wait_for_state(const std::function<bool()>& aCondition, const std::string_view aWhat, const int aCeilingMs)
	{
		wait_for_state(aCondition, aWhat, std::function<void()>{ }, std::chrono::milliseconds{ aCeilingMs });
	}

	/// \brief `wait_for_state` for a course that names no condition.
	inline void wait_for_state(const std::function<bool()>& aCondition)
	{
		wait_for_state(aCondition, "bounded course condition");
	}
} // namespace bpr::tests

#endif // BPR_TESTS_SUPPORT_WAIT_FOR_STATE_HPP
