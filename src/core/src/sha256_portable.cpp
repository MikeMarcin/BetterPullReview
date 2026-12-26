#include "bpr/core/sha256.hpp"

#include "sha256_backend.hpp"

#include <exception>

namespace bpr::core {
	auto sha256_backend::accelerated() noexcept -> std::span<const accelerated_blocks> { return { }; }

	void sha256_backend::hash_blocks(std::uint32_t* const aState, const std::uint8_t* const aData, const std::size_t aBlocks) noexcept
	{
		hacl_blocks(aState, aData, aBlocks);
	}

	auto sha256_backend::one_shot_through_platform(std::size_t) noexcept -> bool { return false; }

	auto sha256_stream::start_platform() noexcept -> bool { return false; }
	void sha256_stream::copy_platform(const sha256_stream&) noexcept { }
	void sha256_stream::destroy_platform() noexcept { }
	void sha256_stream::update_platform(std::span<const std::uint8_t>) noexcept { std::terminate(); }
	auto sha256_stream::finish_platform() noexcept -> std::array<std::uint8_t, 32> { std::terminate(); }
}
