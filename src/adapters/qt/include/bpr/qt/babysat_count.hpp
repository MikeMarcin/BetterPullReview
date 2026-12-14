#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_BABYSAT_COUNT_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_BABYSAT_COUNT_HPP

#include <cstddef>

class QSystemTrayIcon;

namespace bpr::qt {
	/// \brief RFC-BPR-0144 ([[BPR-2567]]). Shows how many babysat pull requests
	/// are raised and unseen: the number on the application's icon, and on the
	/// menu bar or tray item with its tip.
	///
	/// \details `aOwner` names a profile's babysitting; the icon carries the sum
	/// of every owner's count and a tray the sum of the owners shown on it
	/// (macOS has one status item for every profile). A count of zero clears
	/// the owner's share; the tray's own icon and tip come back when its sum is
	/// zero. It counts nothing itself: the core counted.
	void show_babysat_count(const void* aOwner, QSystemTrayIcon* aTray, std::size_t aCount);
	/// \brief The number the application's icon carries now.
	[[nodiscard]] auto babysat_count_shown() noexcept -> std::size_t;
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_BABYSAT_COUNT_HPP
