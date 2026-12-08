#ifndef BPR_SQLITE_INSIGHTS_STORAGE_HPP
#define BPR_SQLITE_INSIGHTS_STORAGE_HPP

#include "bpr/application/insights_host.hpp"

#include <filesystem>

namespace bpr::adapters::sqlite {
	/// \brief [[BPR-2101]]. A folder outside the profile root that agents
	/// fill, measured by name: the retained agent workspaces and the agents'
	/// scratch folders.
	struct insights_measured_folder
	{
		std::string           Name;
		std::filesystem::path Path;
	};
	/// \brief The most entries one folder's walk visits before it reports
	/// what it counted as cut short.
	inline constexpr std::size_t insights_folder_walk_entries = 262'144U;

	/// \brief Opens the profile's private Insights metadata and measures local stores without reading their contents.
	/// \details Git sizes arrive from its adapter's inventory, never a second walk by SQLite.
	/// Each of `aFolders` is measured on the same refresh with a walk that
	/// never follows a link and stops after `insights_folder_walk_entries`.
	[[nodiscard]] auto make_insights_storage(const std::filesystem::path&                                    aRoot,
											 std::function<std::vector<application::insights_storage_row>()> aGitInventory,
											 std::vector<insights_measured_folder>                           aFolders = { }) -> std::unique_ptr<application::insights_storage_port>;
	/// \brief The bounded walk `make_insights_storage` measures a folder
	/// with: regular files' bytes; links and other entries count nothing;
	/// a missing folder is empty. Cut short past `aEntries` entries or at an
	/// entry it cannot read.
	[[nodiscard]] auto measure_insights_folder(const std::string& aName, const std::filesystem::path& aPath, std::size_t aEntries = insights_folder_walk_entries)
		-> application::insights_storage_row;
	/// \brief Records one successful local-store terminal on its existing effect lane.
	void record_insights_review(const std::filesystem::path& aRoot, core::insights_review_event aEvent) noexcept;
	/// \brief Retains a local display label for one already accepted cache identity, never exported.
	[[nodiscard]] auto store_insights_repository_label(const std::filesystem::path& aRoot, const std::string& aCache, const std::string& aName) -> bool;
	/// \brief Byte-only section for an anonymized frozen export; contains no local names or paths.
	[[nodiscard]] auto insights_storage_export(const std::filesystem::path& aRoot) -> std::string;
	/// \brief RFC-BPR-0121 ([[BPR-2084]]). The anonymized export's Agents
	/// section: all-time counts and sums per agent feature, nothing else.
	/// Empty when the store has no agent counts to read.
	[[nodiscard]] auto insights_agents_export_section(const std::filesystem::path& aRoot) -> std::string;
}

#endif
