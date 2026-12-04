#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_ANTIGRAVITY_SETTINGS_FOLDER_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_ANTIGRAVITY_SETTINGS_FOLDER_HPP

#include "bpr/core/antigravity_review_scope.hpp"

#include <chrono>
#include <filesystem>
#include <optional>

/// \file
/// \brief RFC-BPR-0131 amendment of 2026-11-29 ([[BPR-2429]]). The host half
/// of BetterPullReview's own Antigravity settings folder.

namespace bpr::application {
	/// \brief Where a profile keeps its Antigravity settings folder: beside
	/// its other data, so Clear local data and profile removal take it.
	[[nodiscard]] auto antigravity_settings_folder_of(const std::filesystem::path& aProfileDataRoot) -> std::filesystem::path;

	/// \brief Makes the folder owner-only and writes
	/// `core::antigravity_settings_document()` to its
	/// `core::antigravity_settings_file` and
	/// `core::antigravity_review_agent_document()` to its
	/// `core::antigravity_review_agent_file`, replacing whatever is there,
	/// before a launch names it. False, and nothing should start, when the
	/// folder is not one `core::valid_antigravity_settings_folder` accepts,
	/// when it or any parent folder of those files is a link or not a folder,
	/// or when either file cannot be written whole.
	[[nodiscard]] auto prepare_antigravity_settings_folder(const std::filesystem::path& aFolder) -> bool;

	/// \brief RFC-BPR-0134 AC18 ([[BPR-2488]]). When this launch began, as
	/// the folder's own clock says: the time `prepare_antigravity_settings_folder`
	/// last wrote its settings, which it does before every start. None when
	/// there is no settings file to read it from.
	[[nodiscard]] auto antigravity_launch_began(const std::filesystem::path& aFolder) -> std::optional<std::filesystem::file_time_type>;

	/// \brief The most start logs, and bytes of each, the reader reads.
	inline constexpr std::size_t maximum_antigravity_start_logs      = 16U;
	inline constexpr std::size_t maximum_antigravity_start_log_bytes = 4U * 1024U * 1024U;

	/// \brief RFC-BPR-0134 AC18 ([[BPR-2488]]). Reads the start logs
	/// Antigravity wrote in \p aFolder (`core::antigravity_start_log_phrases`)
	/// at or after \p aSince, bounded, following no link, and answers
	/// booleans only: no line, path or count of the log leaves here.
	[[nodiscard]] auto read_antigravity_start_log(const std::filesystem::path& aFolder, std::filesystem::file_time_type aSince) -> core::antigravity_start_log_facts;

	/// \brief How long a start waits, at most, for its log to say what the
	/// check reads, after `session/new` answered.
	inline constexpr std::chrono::milliseconds antigravity_start_log_wait{ 2'000 };

	/// \brief Reads the start log until it settles for \p aRecord (the core
	/// admits it, or it states a fall back or settings that did not load) or
	/// \p aWait has passed, and answers the last reading. A line written a
	/// moment after `session/new` answered is still read before the prompt.
	[[nodiscard]] auto observe_antigravity_start_log(const std::filesystem::path& aFolder, std::filesystem::file_time_type aSince, const core::antigravity_qualification& aRecord,
													 std::chrono::milliseconds aWait = antigravity_start_log_wait) -> core::antigravity_start_log_facts;
} // namespace bpr::application

#endif
