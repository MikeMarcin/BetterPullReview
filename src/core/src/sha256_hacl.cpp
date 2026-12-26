#include "bpr/core/sha256.hpp"

#include "sha256_backend.hpp"

extern "C" {
#include <internal/Hacl_Hash_SHA2.h>
}

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>

/// \file
/// \brief The SHA-256 stream and one-shot digest over the build's backend, and
/// HACL*'s blocks.
/// \details [[BPR-1451]]. HACL*'s generated SHA-2
/// (cmake/BprHaclSha2Provider.cmake) gives the initial state and the portable
/// block function. Its streaming API, which allocates, is never called.
/// Padding is here once for every block function.
namespace bpr::core {
	namespace {
		constexpr std::size_t block_bytes = 64U;
		// Hacl_Hash_SHA2_sha256_update_nblocks takes a 32-bit length, so whole
		// blocks are handed over at most a gibibyte at a time.
		constexpr std::size_t most_blocks_per_call = (std::size_t{ 1 } << 30U) / block_bytes;

		/// \brief The digest of a message whose whole blocks are in \p aState
		/// already: pads the fewer-than-64 bytes of \p aTail (FIPS 180-4, 5.1.1).
		[[nodiscard]] auto finished(std::array<std::uint32_t, 8>& aState, const std::span<const std::uint8_t> aTail, const std::uint64_t aByteCount) noexcept
			-> std::array<std::uint8_t, 32>
		{
			// The length's eight bytes and the marker may need a second block.
			auto last                                   = std::array<std::uint8_t, 2U * block_bytes>{ };
			*std::ranges::copy(aTail, last.begin()).out = 0x80U;
			const auto blocks                           = aTail.size() < block_bytes - sizeof(std::uint64_t) ? std::size_t{ 1U } : std::size_t{ 2U };
			const auto bitCount                         = aByteCount << 3U;
			for (std::size_t index = 0U; index < sizeof(bitCount); ++index) {
				last[blocks * block_bytes - 1U - index] = static_cast<std::uint8_t>(bitCount >> (8U * index));
			}
			sha256_backend::hash_blocks(aState.data(), last.data(), blocks);
			auto result = std::array<std::uint8_t, 32>{ };
			Hacl_Hash_SHA2_sha256_finish(aState.data(), result.data());
			return result;
		}
	}

	void sha256_backend::hacl_blocks(std::uint32_t* const aState, const std::uint8_t* const aData, const std::size_t aBlocks) noexcept
	{
		auto rest = std::span{ aData, aBlocks * block_bytes };
		while (!rest.empty()) {
			const auto taken = std::min(rest.size(), most_blocks_per_call * block_bytes);
			// HACL* takes the input through a non-const pointer but only reads
			// it, so the caller's const bytes are never written.
			Hacl_Hash_SHA2_sha256_update_nblocks(static_cast<std::uint32_t>(taken), const_cast<std::uint8_t*>(rest.data()), aState);
			rest = rest.subspan(taken);
		}
	}

	auto sha256(const std::span<const std::uint8_t> aBytes) noexcept -> std::array<std::uint8_t, 32>
	{
		if (sha256_backend::one_shot_through_platform(aBytes.size())) {
			auto stream = sha256_stream{ };
			stream.update(aBytes);
			return stream.finish();
		}
		auto state = std::array<std::uint32_t, 8>{ };
		Hacl_Hash_SHA2_sha256_init(state.data());
		const auto blocks = aBytes.size() / block_bytes;
		if (blocks != 0U) {
			sha256_backend::hash_blocks(state.data(), aBytes.data(), blocks);
		}
		return finished(state, aBytes.subspan(blocks * block_bytes), aBytes.size());
	}

	sha256_stream::sha256_stream() noexcept
	{
		PlatformActive = start_platform();
		if (!PlatformActive) {
			Hacl_Hash_SHA2_sha256_init(State.data());
		}
	}

	sha256_stream::sha256_stream(const sha256_stream& aOther) noexcept
		: State(aOther.State)
		, Block(aOther.Block)
		, BlockSize(aOther.BlockSize)
		, ByteCount(aOther.ByteCount)
		, PlatformActive(aOther.PlatformActive)
	{
		if (PlatformActive) {
			copy_platform(aOther);
		}
	}

	auto sha256_stream::operator=(const sha256_stream& aOther) noexcept -> sha256_stream&
	{
		if (this != &aOther) {
			auto copy = aOther;
			swap(copy);
		}
		return *this;
	}

	sha256_stream::sha256_stream(sha256_stream&& aOther) noexcept
		: State(aOther.State)
		, Block(aOther.Block)
		, BlockSize(aOther.BlockSize)
		, ByteCount(aOther.ByteCount)
		, PlatformHandle(std::exchange(aOther.PlatformHandle, nullptr))
		, PlatformActive(std::exchange(aOther.PlatformActive, false))
	{
	}

	auto sha256_stream::operator=(sha256_stream&& aOther) noexcept -> sha256_stream&
	{
		if (this != &aOther) {
			auto moved = std::move(aOther);
			swap(moved);
		}
		return *this;
	}

	sha256_stream::~sha256_stream() noexcept
	{
		if (PlatformActive) {
			destroy_platform();
		}
	}

	void sha256_stream::swap(sha256_stream& aOther) noexcept
	{
		std::swap(State, aOther.State);
		std::swap(Block, aOther.Block);
		std::swap(BlockSize, aOther.BlockSize);
		std::swap(ByteCount, aOther.ByteCount);
		std::swap(PlatformHandle, aOther.PlatformHandle);
		std::swap(PlatformActive, aOther.PlatformActive);
	}

	void sha256_stream::update(const std::span<const std::uint8_t> aBytes) noexcept
	{
		if (PlatformActive) {
			update_platform(aBytes);
			return;
		}
		ByteCount += aBytes.size();
		auto rest = aBytes;
		// Top up a partly filled block first, then hash whole blocks straight
		// from the input, and keep only the tail ([[BPR-1358]]).
		if (BlockSize != 0U) {
			const auto take = std::min(Block.size() - BlockSize, rest.size());
			std::copy_n(rest.begin(), take, Block.begin() + static_cast<std::ptrdiff_t>(BlockSize));
			BlockSize += take;
			rest = rest.subspan(take);
			if (BlockSize != Block.size()) {
				return;
			}
			sha256_backend::hash_blocks(State.data(), Block.data(), 1U);
			BlockSize = 0U;
		}
		if (const auto blocks = rest.size() / block_bytes; blocks != 0U) {
			sha256_backend::hash_blocks(State.data(), rest.data(), blocks);
			rest = rest.subspan(blocks * block_bytes);
		}
		std::ranges::copy(rest, Block.begin());
		BlockSize = rest.size();
	}

	auto sha256_stream::finish() noexcept -> std::array<std::uint8_t, 32>
	{
		if (PlatformActive) {
			return finish_platform();
		}
		return finished(State, std::span{ Block }.first(BlockSize), ByteCount);
	}
}
