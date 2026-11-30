#include "bpr/application/antigravity_settings_folder.hpp"

#include "bpr/core/antigravity_review_scope.hpp"

#include <fstream>
#include <string>
#include <system_error>

namespace bpr::application {
	namespace {
		[[nodiscard]] auto private_folder(const std::filesystem::path& aFolder) -> bool
		{
			auto error = std::error_code{ };
			std::filesystem::create_directories(aFolder, error);
			if (error) {
				return false;
			}
			const auto status = std::filesystem::symlink_status(aFolder, error);
			if (error || !std::filesystem::is_directory(status) || std::filesystem::is_symlink(status)) {
				return false;
			}
			std::filesystem::permissions(aFolder, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace, error);
			return !error;
		}
	} // namespace

	auto antigravity_settings_folder_of(const std::filesystem::path& aProfileDataRoot) -> std::filesystem::path
	{
		return aProfileDataRoot.empty() ? std::filesystem::path{ } : aProfileDataRoot / std::string{ core::antigravity_settings_folder_name };
	}

	auto prepare_antigravity_settings_folder(const std::filesystem::path& aFolder) -> bool
	{
		if (!core::valid_antigravity_settings_folder(aFolder.string()) || !private_folder(aFolder)) {
			return false;
		}
		const auto file = aFolder / std::filesystem::path{ std::string{ core::antigravity_settings_file } };
		if (!private_folder(file.parent_path())) {
			return false;
		}
		// Written beside it, then moved over it: Antigravity never reads half.
		auto       error   = std::error_code{ };
		const auto partial = file.parent_path() / "settings.json.bpr-partial";
		std::filesystem::remove(partial, error);
		{
			auto       out      = std::ofstream{ partial, std::ios::binary | std::ios::trunc };
			const auto document = core::antigravity_settings_document();
			out.write(document.data(), static_cast<std::streamsize>(document.size()));
			out.close();
			if (!out) {
				std::filesystem::remove(partial, error);
				return false;
			}
		}
		std::filesystem::permissions(partial, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace, error);
		std::filesystem::rename(partial, file, error);
		if (error) {
			std::filesystem::remove(partial, error);
			return false;
		}
		return true;
	}
} // namespace bpr::application
