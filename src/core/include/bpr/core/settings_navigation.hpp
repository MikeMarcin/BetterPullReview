#ifndef BPR_CORE_SETTINGS_NAVIGATION_HPP
#define BPR_CORE_SETTINGS_NAVIGATION_HPP

/// \file
/// \brief [[BPR-NNNN]]. Which page the Settings window opens on.
///
/// \details The owner, 2026-12-05: "It's weird that settings doesn't open to
/// the first menu or last selected menu. It seems to just be hard coded to
/// open to appearance?" Settings opened without a page (the Settings… menu
/// item and Command-comma) opens on the page it last showed; with none, or
/// one no longer listed, on the first page listed. A way in that names a page
/// (an Open settings button) opens on that page, or on the first listed when
/// that page is withdrawn.
///
/// Pages are named by their sidebar row, so the rule knows nothing of what a
/// page holds. Pure: equal inputs give equal answers.

#include <cstddef>
#include <optional>
#include <span>

namespace bpr::core {
	/// \brief The sidebar row Settings opens on.
	///
	/// \param aRequested The row a way in names, or none for "where it was".
	/// \param aRemembered The row Settings last showed, or none before it has
	/// shown one.
	/// \param aListed Whether each row is listed, in sidebar order.
	/// \returns The requested row when listed; without a request, the
	/// remembered row when listed; otherwise the first listed row. None when
	/// no row is listed.
	[[nodiscard]] auto settings_page_to_open(
		std::optional<std::size_t> aRequested,
		std::optional<std::size_t> aRemembered,
		std::span<const bool>      aListed) noexcept -> std::optional<std::size_t>;
} // namespace bpr::core

#endif
