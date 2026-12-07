#ifndef BPR_SRC_APP_SRC_TEST_JITTER_HPP
#define BPR_SRC_APP_SRC_TEST_JITTER_HPP

/// \file
/// \brief Seeded timing jitter for tests-on builds.
///
/// \details RFC-BPR-0136 ([[BPR-2537]]). Compiled only under
/// `BPR_BUILD_TESTING`; a tests-off build has none of it. With
/// `BPR_TEST_JITTER_SEED` set, the process prints
/// `bpr-test-jitter: seed=<n> max_ms=<m>` once and delays, by a bounded
/// pseudo-random amount, three points of the host: an effect's start on a
/// `worker_executor` lane, a completion an effect lane posts to the profile's
/// completion lane, and each SQLite write transaction committed on an effect
/// lane (just before its commit, holding the write lock). The ceiling is
/// `BPR_TEST_JITTER_MAX_MS`, default 200.
///
/// Each lane draws from its own generator, seeded from the run's seed and the
/// lane's construction order, so the same seed and the same sequence of
/// effects give the same delays. Real threads can still interleave
/// differently: a seed narrows a failure, it does not promise a replay.
/// Jitter changes when things happen, never what the core decides. Only an
/// effect lane's thread is delayed; the Qt thread and a course's own code
/// never are.

#if defined(BPR_BUILD_TESTING)
	#include <cstdint>

namespace bpr::app::test_jitter {
	/// \brief Where a delay is taken.
	enum class point : std::uint8_t {
		effect_start,
		completion,
		commit,
	};

	/// \brief Reads the environment once and prints the seed line if jitter is on.
	/// \return Whether jitter is on for this process.
	[[nodiscard]] auto configure() noexcept -> bool;

	/// \brief The next effect lane's index, in construction order.
	[[nodiscard]] auto next_lane() noexcept -> std::uint64_t;

	/// \brief Binds the calling thread, a lane's worker, to lane `aLane`'s generator.
	void enter_lane(std::uint64_t aLane) noexcept;

	/// \brief Sleeps a seeded amount when jitter is on and the calling thread is
	/// an effect lane's worker; otherwise returns at once.
	void delay(point aPoint) noexcept;

	/// \brief `delay(point::commit)`, in the shape SQLite's commit observer takes.
	void observe_commit() noexcept;
} // namespace bpr::app::test_jitter
#endif

#endif // BPR_SRC_APP_SRC_TEST_JITTER_HPP
