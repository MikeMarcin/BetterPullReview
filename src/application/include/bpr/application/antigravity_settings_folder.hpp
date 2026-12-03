#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_ANTIGRAVITY_SETTINGS_FOLDER_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_ANTIGRAVITY_SETTINGS_FOLDER_HPP

#include <filesystem>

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
} // namespace bpr::application

#endif
