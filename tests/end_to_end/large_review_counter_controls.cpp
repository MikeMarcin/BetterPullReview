/// \file
/// \brief [[BPR-1768]]. Exercise the large-review counters with a known
/// allocation. Take all the samples on the main thread. The allocating
/// thread stays alive through the free, so a thread's exit cannot make an
/// incomplete counter appear to cover its allocations.

#include "large_review_observers.hpp"

#if defined(BPR_BENCH_MIMALLOC)
	#include <mimalloc-stats.h>
#endif

#include <array>
#include <barrier>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <thread>
#include <vector>

namespace {
	using namespace bpr::e2e::large_review;
	constexpr auto bytes = std::size_t{ 64U * 1024U * 1024U };

	struct sample
	{
		std::optional<native_process_memory> Process;
		std::uint64_t                        Heap = 0;
		std::optional<std::int64_t>          Allocator;
	};

	// Never unwind across a rendezvous. A missing process sample fails
	// the course after the worker has been released.
	auto observe() noexcept -> sample
	{
		auto result = sample{ };
		try {
			result.Process = native_process_memory_sample();
			result.Heap    = native_live_heap_bytes();
#if defined(BPR_BENCH_MIMALLOC)
			mi_stats_t stats{ };
			mi_stats_init(&stats);
			if (mi_stats_get(&stats)) {
				result.Allocator = stats.malloc_normal.current + stats.malloc_huge.current;
			}
#endif
		} catch (...) {
			result.Process.reset();
		}
		return result;
	}

	auto control(const bool aWorker, const std::size_t aCount) -> bool
	{
		constexpr auto phases  = std::array{ "empty", "held", "held_after_collection", "freed" };
		auto           records = std::array<sample, phases.size()>{ };
		auto           ready   = std::barrier<>{ 2 };
		auto           valid   = true;
		auto           release = native_allocator_release_result{ };
		auto           cost    = std::int64_t{ 0 };
		const auto     at      = [&](const std::size_t aIndex) {
			if (aWorker) {
				ready.arrive_and_wait();
				ready.arrive_and_wait();
			} else {
				records[aIndex] = observe();
			}
		};
		// Reserve before starting a worker. Once it starts, even a failed
		// allocation must reach every rendezvous before either side exits.
		using block  = std::unique_ptr<unsigned char[], decltype(&std::free)>;
		auto storage = std::vector<block>{ };
		storage.reserve(aCount);
		const auto exercise = [&] {
			const auto size = bytes / aCount;
			at(0);
			for (auto i = std::size_t{ 0 }; i < aCount; ++i) {
				auto* const data = static_cast<unsigned char*>(std::malloc(size));
				if (data == nullptr) {
					valid = false;
					break;
				}
				storage.emplace_back(data, &std::free);
#if defined(BPR_BENCH_MIMALLOC)
				valid = valid && mi_is_in_heap_region(data);
#endif
				// Force backing pages without assuming their physical size.
				for (auto offset = std::size_t{ 0 }; offset < size; offset += 4096U) {
					static_cast<volatile unsigned char*>(data)[offset] = 0x5a;
				}
			}
			at(1);
			const auto start = std::chrono::steady_clock::now();
			release          = native_allocator_release();
			cost             = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - start).count();
			at(2);
			for (const auto& item : storage) {
				valid = valid && static_cast<volatile unsigned char*>(item.get())[0] == 0x5a;
			}
			storage.clear();
			at(3);
		};
		if (aWorker) {
			const auto worker = std::jthread{ exercise };
			for (auto& record : records) {
				ready.arrive_and_wait();
				record = observe();
				ready.arrive_and_wait();
			}
		} else {
			exercise();
		}
		if (!valid) {
			std::cerr << "The selected allocator did not supply the complete control.\n";
			return false;
		}
		for (auto i = std::size_t{ 0 }; i < records.size(); ++i) {
			const auto& record = records[i];
			if (!record.Process) {
				return false;
			}
			std::cout << "memory-control worker=" << aWorker << " blocks=" << aCount << " phase=" << phases[i]
					  << " known=" << ((i == 1U || i == 2U) ? bytes : 0U) << " resident=" << record.Process->ResidentBytes
					  << " footprint=" << record.Process->FootprintBytes << " peak=" << record.Process->LifetimePeakFootprintBytes
					  << " native_heap=" << record.Heap << " covers=" << native_live_heap_covers_allocator() << " mi_current=";
			if (record.Allocator) {
				std::cout << *record.Allocator;
			} else {
				std::cout << "unavailable";
			}
			std::cout << '\n';
		}
		std::cout << "collection method=" << release.Method << " ns=" << cost << " result=" << release.Result << '\n';
		// Only test a claim the benchmark makes. RSS, commit, reusable
		// pages and aggregated mimalloc statistics are not live heap.
		const auto held = records[1].Heap;
		return release.Supported && (!native_live_heap_covers_allocator() || (records[0].Heap > 0U && records[3].Heap > 0U && held >= bytes && held - bytes >= records[0].Heap && held > records[3].Heap));
	}
}

auto main() -> int
{
	std::cout << bpr::e2e::large_review::native_memory_method() << '\n';
	auto valid = true;
	for (const auto count : { 1U, 1024U }) {
		for (const auto worker : { false, true }) {
			valid = control(worker, count) && valid;
		}
	}
	if (!valid) {
		std::cerr << "Could not establish allocation, collection or claimed native counter coverage.\n";
		return EXIT_FAILURE;
	}
	std::cout << "MEMORY_COUNTER_CONTROLS_COMPLETE\n";
	return EXIT_SUCCESS;
}
