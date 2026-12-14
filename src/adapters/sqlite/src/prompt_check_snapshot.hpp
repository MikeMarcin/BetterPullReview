#ifndef BPR_SQLITE_PROMPT_CHECK_SNAPSHOT_HPP
#define BPR_SQLITE_PROMPT_CHECK_SNAPSHOT_HPP
#include "storage_internal.hpp"
#include <functional>
#include <optional>
#include <string>
namespace bpr::adapters::sqlite {
	struct prompt_check_settings;
}
namespace bpr::adapters::sqlite::detail {
	/// Read a private regular file by its checked handle. Empty optional
	/// means absent. An error is distinct from an absent or empty file.
	[[nodiscard]] auto private_snapshot_bytes(const std::filesystem::path& aPath) -> std::expected<std::optional<std::string>, state_directory_failure>;
	/// Visit a stable copy of a database and its WAL. A null handle is
	/// an absent database. Never connect SQLite to the original file.
	[[nodiscard]] auto visit_store_snapshot(const std::filesystem::path& aPath, const std::function<bool(sqlite3*)>& aRead) -> bool;
	[[nodiscard]] auto read_prompt_settings(const std::filesystem::path& aRoot, prompt_check_settings& aSettings) -> bool;
}
#endif
