#ifndef BPR_SRC_ADAPTERS_GITHUB_SRC_PLATFORM_BODY_DIGEST_HPP
#define BPR_SRC_ADAPTERS_GITHUB_SRC_PLATFORM_BODY_DIGEST_HPP

#include "bpr/application/body_digest_port.hpp"

#include <span>
#include <string_view>

/// \file
/// \brief [[BPR-1447]] [[BPR-1449]] [[BPR-2708]]. Feedback SHA-256 on the
/// provider's worker: system libcrypto on Linux, and core SHA-256 elsewhere.
namespace bpr::adapters::github {
	class platform_body_digest final : public application::body_digest_port
	{
	public:
		void digest(std::span<const std::string_view> aBodies, std::span<application::body_digest> aDigests) const override;
	};

	/// \brief Which backend `platform_body_digest` uses on this build:
	/// `libcrypto` or `core`.
	[[nodiscard]] auto platform_body_digest_backend() noexcept -> std::string_view;
}

#endif
