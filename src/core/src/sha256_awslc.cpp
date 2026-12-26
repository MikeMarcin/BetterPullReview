#include "bpr/core/sha256.hpp"

#include "sha256_backend.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <span>

#if defined(__x86_64__)
	#include <cpuid.h>
#endif

/// \file
/// \brief macOS and Linux: AWS-LC's SHA-256 assembly
/// (cmake/BprAwsLcSha256Provider.cmake), chosen once for the CPU, with HACL*
/// where the CPU has none of it. Which function runs changes only the time a
/// digest takes, never the digest.
extern "C" {
// NOLINTBEGIN(readability-identifier-naming): AWS-LC's names, prefixed by the provider.
void bpr_awslc_sha256_block_data_order_hw(std::uint32_t* aState, const std::uint8_t* aData, std::size_t aBlocks);
#if defined(__x86_64__)
void bpr_awslc_sha256_block_data_order_avx(std::uint32_t* aState, const std::uint8_t* aData, std::size_t aBlocks);
void bpr_awslc_sha256_block_data_order_ssse3(std::uint32_t* aState, const std::uint8_t* aData, std::size_t aBlocks);
#endif
// NOLINTEND(readability-identifier-naming)
}

namespace bpr::core {
	namespace sha256_backend {
		namespace {
			struct supported_blocks
			{
				std::array<accelerated_blocks, 3> Functions{ };
				std::size_t                       Count = 0U;

				void add(const accelerated_blocks& aFunction) noexcept
				{
					Functions[Count] = aFunction;
					++Count;
				}
			};

			/// AWS-LC's own order and conditions (`crypto/fipsmodule/sha`).
			[[nodiscard]] auto detect() noexcept -> supported_blocks
			{
				auto result = supported_blocks{ };
#if defined(__x86_64__)
				__builtin_cpu_init();
				const auto ssse3 = __builtin_cpu_supports("ssse3") != 0;
				// The compiler's own check covers the operating system's
				// support for the AVX registers too, but not SHA extensions.
				const auto   avx      = __builtin_cpu_supports("avx") != 0;
				unsigned int a        = 0U;
				unsigned int features = 0U;
				unsigned int c        = 0U;
				unsigned int d        = 0U;
				const auto   sha      = __get_cpuid_count(7U, 0U, &a, &features, &c, &d) != 0 && (features & (1U << 29U)) != 0U;
				if (sha && ssse3) {
					result.add({ .Name = "hw", .Blocks = &bpr_awslc_sha256_block_data_order_hw });
				}
				// It leans on SHLD and SHRD, which AMD CPUs with AVX but no SHA
				// extensions run slowly; those take the SSSE3 function.
				const auto intel = __builtin_cpu_is("intel") != 0;
				if (avx && ssse3 && intel) {
					result.add({ .Name = "avx", .Blocks = &bpr_awslc_sha256_block_data_order_avx });
				}
				if (ssse3) {
					result.add({ .Name = "ssse3", .Blocks = &bpr_awslc_sha256_block_data_order_ssse3 });
				}
#elif defined(__ARM_FEATURE_SHA2)
				// The compiler targets CPUs that all have it, as every Mac with
				// Apple silicon does. An ARM build that does not say so uses HACL*.
				result.add({ .Name = "hw", .Blocks = &bpr_awslc_sha256_block_data_order_hw });
#endif
				return result;
			}
		}

		auto accelerated() noexcept -> std::span<const accelerated_blocks>
		{
			static const auto supported = detect();
			return std::span{ supported.Functions }.first(supported.Count);
		}

		void hash_blocks(std::uint32_t* const aState, const std::uint8_t* const aData, const std::size_t aBlocks) noexcept
		{
#if defined(__ARM_FEATURE_SHA2)
			bpr_awslc_sha256_block_data_order_hw(aState, aData, aBlocks);
#else
			static const auto chosen = accelerated().empty() ? block_function{ &hacl_blocks } : accelerated().front().Blocks;
			chosen(aState, aData, aBlocks);
#endif
		}

		auto one_shot_through_platform(std::size_t) noexcept -> bool { return false; }
	}

	auto sha256_stream::start_platform() noexcept -> bool { return false; }
	void sha256_stream::copy_platform(const sha256_stream&) noexcept { }
	void sha256_stream::destroy_platform() noexcept { }
	void sha256_stream::update_platform(std::span<const std::uint8_t>) noexcept { std::terminate(); }
	auto sha256_stream::finish_platform() noexcept -> std::array<std::uint8_t, 32> { std::terminate(); }
}
