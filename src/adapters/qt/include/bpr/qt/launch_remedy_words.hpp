#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LAUNCH_REMEDY_WORDS_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LAUNCH_REMEDY_WORDS_HPP

#include "bpr/core/launch_profile.hpp"

#include <QString>

/// \file
/// \brief RFC-BPR-0134 ([[BPR-2485]]). The words a remedy is shown in,
/// shared by the failure card's Fix row and Test this agent's table.
namespace bpr::qt {
	/// \brief What an edit sets, as the Fix row and a tried row name it:
	/// "Write folders as --add-dir=PATH". Empty for `none`.
	[[nodiscard]] auto launch_remedy_setting(core::launch_remedy aRemedy) -> QString;
	/// \brief Where on Launch Options a person makes it by hand, or, for a
	/// remedy that is not an edit, the setting it points at, in one
	/// sentence. Empty for `none`.
	[[nodiscard]] auto launch_remedy_hint(core::launch_remedy aRemedy) -> QString;
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LAUNCH_REMEDY_WORDS_HPP
