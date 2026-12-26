#ifndef BPR_SRC_CORE_SRC_SHA256_BACKEND_HPP
#define BPR_SRC_CORE_SRC_SHA256_BACKEND_HPP

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

/// \file
/// \brief What `sha256_hacl.cpp`'s wrapper takes from the build's one SHA-256
/// backend: `sha256_awslc.cpp`, `sha256_cng.cpp` or `sha256_portable.cpp`.
namespace bpr::core::sha256_backend {
	/// \brief Hashes \p aBlocks whole 64-byte blocks into \p aState.
	/// \details No first-party type crosses it, so the same upstream sources and
	/// test vectors serve another project. \p aBlocks is never zero.
	using block_function = void (*)(std::uint32_t* aState, const std::uint8_t* aData, std::size_t aBlocks);

	/// \brief HACL*'s blocks: the portable build's, every backend's fallback,
	/// and the reference each accelerated function is tested against.
	void hacl_blocks(std::uint32_t* aState, const std::uint8_t* aData, std::size_t aBlocks) noexcept;

	/// \brief The backend's blocks on this CPU.
	void hash_blocks(std::uint32_t* aState, const std::uint8_t* aData, std::size_t aBlocks) noexcept;

	/// \brief Whether one whole input of \p aBytes is faster through the
	/// platform's own hash object than through `hash_blocks`.
	[[nodiscard]] auto one_shot_through_platform(std::size_t aBytes) noexcept -> bool;

	/// \brief One accelerated block function.
	struct accelerated_blocks
	{
		std::string_view Name;
		block_function   Blocks = nullptr;
	};

	/// \brief Every accelerated block function this CPU can run, preferred
	/// first; none in a portable or CNG build.
	/// \details `hash_blocks` uses the first, or HACL* when there is none. The
	/// tests compare each with HACL*.
	[[nodiscard]] auto accelerated() noexcept -> std::span<const accelerated_blocks>;
}

#endif
