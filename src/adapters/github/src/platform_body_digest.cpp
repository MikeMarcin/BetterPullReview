#include "platform_body_digest.hpp"

#include <stdexcept>

#if defined(__linux__)
	#include <openssl/evp.h>
#endif

namespace bpr::adapters::github {
	void platform_body_digest::digest(const std::span<const std::string_view> aBodies, const std::span<application::body_digest> aDigests) const
	{
		if (aBodies.size() != aDigests.size()) {
			throw std::invalid_argument{ "one digest for each body" };
		}
#if defined(__linux__)
		for (std::size_t index = 0U; index < aBodies.size(); ++index) {
			const auto   body = aBodies[index];
			unsigned int size = 0U;
			if (EVP_Digest(body.data(), body.size(), aDigests[index].data(), &size, EVP_sha256(), nullptr) != 1 || size != aDigests[index].size()) {
				// Retry the entire batch so no partial native result reaches the caller.
				application::core_body_digest{ }.digest(aBodies, aDigests);
				return;
			}
		}
#else
		application::core_body_digest{ }.digest(aBodies, aDigests);
#endif
	}

	auto platform_body_digest_backend() noexcept -> std::string_view
	{
#if defined(__linux__)
		return "libcrypto";
#else
		return "core";
#endif
	}
}
