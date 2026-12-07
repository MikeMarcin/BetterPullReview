#include "test_jitter.hpp"

#if defined(BPR_BUILD_TESTING)
	#include <QString>
	#include <QtGlobal>

	#include <algorithm>
	#include <atomic>
	#include <chrono>
	#include <cstdio>
	#include <optional>
	#include <thread>

namespace bpr::app::test_jitter {
	namespace {
		/// \brief Read once: absent means jitter is off.
		struct settings final
		{
			std::uint64_t Seed      = 0U;
			std::uint32_t MaximumMs = 200U;
		};

		constexpr std::uint32_t default_maximum_ms = 200U;
		constexpr std::uint32_t ceiling_maximum_ms = 5'000U;

		/// \brief SplitMix64: a small, fixed generator, the same on every platform.
		[[nodiscard]] constexpr auto mix(std::uint64_t aValue) noexcept -> std::uint64_t
		{
			aValue += 0x9E37'79B9'7F4A'7C15ULL;
			aValue = (aValue ^ (aValue >> 30U)) * 0xBF58'476D'1CE4'E5B9ULL;
			aValue = (aValue ^ (aValue >> 27U)) * 0x94D0'49BB'1331'11EBULL;
			return aValue ^ (aValue >> 31U);
		}

		[[nodiscard]] auto read_settings() noexcept -> std::optional<settings>
		{
			try {
				auto       parsed = false;
				const auto seed   = qEnvironmentVariable("BPR_TEST_JITTER_SEED").toULongLong(&parsed);
				if (!parsed) {
					return std::nullopt;
				}
				auto result              = settings{ };
				result.Seed              = seed;
				auto       maximumParsed = false;
				const auto maximum       = qEnvironmentVariable("BPR_TEST_JITTER_MAX_MS").toUInt(&maximumParsed);
				result.MaximumMs         = maximumParsed ? std::min(maximum, ceiling_maximum_ms) : default_maximum_ms;
				std::fprintf(stderr, "bpr-test-jitter: seed=%llu max_ms=%u\n", static_cast<unsigned long long>(result.Seed), result.MaximumMs);
				std::fflush(stderr);
				return result;
			} catch (...) {
				return std::nullopt;
			}
		}

		[[nodiscard]] auto current() noexcept -> const std::optional<settings>&
		{
			static const auto value = read_settings();
			return value;
		}

		std::atomic<std::uint64_t> Lanes{ 0U };

		/// \brief The calling lane's generator state; empty off an effect lane.
		thread_local std::optional<std::uint64_t> LaneState;
	} // namespace

	auto configure() noexcept -> bool
	{
		return current().has_value();
	}

	auto next_lane() noexcept -> std::uint64_t
	{
		return Lanes.fetch_add(1U);
	}

	void enter_lane(const std::uint64_t aLane) noexcept
	{
		if (const auto& active = current()) {
			LaneState = mix(active->Seed ^ mix(aLane));
		}
	}

	void delay(const point aPoint) noexcept
	{
		const auto& active = current();
		if (!active || !LaneState || active->MaximumMs == 0U) {
			return;
		}
		LaneState        = mix(*LaneState + static_cast<std::uint64_t>(aPoint));
		const auto pause = std::chrono::milliseconds{ *LaneState % (static_cast<std::uint64_t>(active->MaximumMs) + 1U) };
		if (pause.count() > 0) {
			try {
				std::this_thread::sleep_for(pause);
			} catch (...) {
				// A delay that cannot be taken is only a lost delay.
			}
		}
	}

	void observe_commit() noexcept
	{
		delay(point::commit);
	}
} // namespace bpr::app::test_jitter
#endif
