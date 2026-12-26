#ifndef BPR_CORE_KNOWN_FILE_IDENTITIES_HPP
#define BPR_CORE_KNOWN_FILE_IDENTITIES_HPP

#include "bpr/core/diff_model.hpp"

#include <string>
#include <unordered_map>

/// \file
/// \brief File identities a caller keeps, so a path it asks about again and
/// again is hashed once.
namespace bpr::core {
	/// \brief Each path's identity, as `file_identity_of` gave it. A path's
	/// identity never changes, so an entry never goes stale; the caller bounds
	/// how many it keeps.
	using known_file_identities = std::unordered_map<std::string, file_identity>;

	/// \brief `file_identity_of(aPath)`, derived only when \p aKnown has no
	/// entry for the path, and kept there.
	[[nodiscard]] inline auto file_identity_of(const std::string& aPath, known_file_identities& aKnown) -> file_identity
	{
		auto held = aKnown.find(aPath);
		if (held == aKnown.end()) {
			held = aKnown.emplace(aPath, file_identity_of(aPath)).first;
		}
		return held->second;
	}
}

#endif
