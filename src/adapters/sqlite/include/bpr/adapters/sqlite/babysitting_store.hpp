#ifndef BPR_SQLITE_BABYSITTING_STORE_HPP
#define BPR_SQLITE_BABYSITTING_STORE_HPP

#include "bpr/core/babysitting.hpp"

#include <filesystem>

/// \file
/// \brief RFC-BPR-0138 ([[BPR-2552]]). `state/v1/babysitting.sqlite3`: the
/// profile's babysat pull requests, what is remembered about each between
/// reads, their activity logs, Pause and the defaults.
/// \details A file of its own, written whole in one transaction. Rows hold
/// the host, account, repository and number of each babysat pull request,
/// check names, logins, short commit ids, counts and times, and the log's
/// words made of them; never source, a title or comment text. Enumerations
/// are stored by value; a row with a value this build does not know is left
/// out when read.
namespace bpr::adapters::sqlite {
	/// \brief Reads the state under the profile root. A store that cannot be
	/// opened or read, or that a newer build wrote, reads as none babysat.
	[[nodiscard]] auto load_babysitting(const std::filesystem::path& aRoot) noexcept -> core::babysitting_state;

	/// \brief Writes the state under the profile root in one transaction.
	/// Refuses, and leaves the rows, when a newer build wrote them.
	[[nodiscard]] auto store_babysitting(const std::filesystem::path& aRoot, const core::babysitting_state& aState) noexcept -> bool;
}

#endif
