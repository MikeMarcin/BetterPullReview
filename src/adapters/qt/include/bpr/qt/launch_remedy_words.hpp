#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LAUNCH_REMEDY_WORDS_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LAUNCH_REMEDY_WORDS_HPP

#include "bpr/core/launch_profile.hpp"

#include <QString>

/// \file
/// \brief RFC-BPR-0134 ([[BPR-2485]]). The words a remedy is shown in,
/// shared by the failure card's Fix row and Test this agent's table; and
/// ([[BPR-2486]]) a profile's Standard and the rule it breaks, for an
/// import's preview.
namespace bpr::qt {
	/// \brief What an edit sets, as the Fix row and a tried row name it:
	/// "Write folders as --add-dir=PATH". Empty for `none`.
	[[nodiscard]] auto launch_remedy_setting(core::launch_remedy aRemedy) -> QString;
	/// \brief Where on Launch Options a person makes it by hand, or, for a
	/// remedy that is not an edit, the setting it points at, in one
	/// sentence. Empty for `none`.
	[[nodiscard]] auto launch_remedy_hint(core::launch_remedy aRemedy) -> QString;
	/// \brief [[BPR-2495]]. What a failure card says beside "No change to
	/// its command line is known to fix this" when the remedies table has
	/// no edit left for \p aFailure; empty when it says nothing more.
	[[nodiscard]] auto launch_failure_without_fix(core::launch_failure aFailure) -> QString;
	/// \brief [[BPR-2486]]. A built-in profile's name: "Standard for a launcher".
	[[nodiscard]] auto launch_standard_name(core::launch_standard aStandard) -> QString;
	/// \brief [[BPR-2486]] (AC04). The rule a profile breaks, in one
	/// sentence, as an import's preview names it.
	[[nodiscard]] auto launch_problem_words(core::launch_profile_problem aProblem) -> QString;
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LAUNCH_REMEDY_WORDS_HPP
