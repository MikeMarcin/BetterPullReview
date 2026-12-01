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

		[[nodiscard]] auto private_path_under(const std::filesystem::path& aRoot, const std::filesystem::path& aRelativeDirectory) -> bool
		{
			auto current = aRoot;
			for (const auto& component : aRelativeDirectory) {
				current /= component;
				if (!private_folder(current)) {
					return false;
				}
			}
			return true;
		}

		[[nodiscard]] auto write_private_file(const std::filesystem::path& aRoot, const std::string_view aRelativeFile, const std::string_view aDocument, const std::string_view aPartialName) -> bool
		{
			const auto relative = std::filesystem::path{ std::string{ aRelativeFile } };
			if (!private_path_under(aRoot, relative.parent_path())) {
				return false;
			}
			const auto file = aRoot / relative;
			// Written beside it, then moved over it: Antigravity never reads half.
			auto       error   = std::error_code{ };
			const auto partial = file.parent_path() / std::string{ aPartialName };
			std::filesystem::remove(partial, error);
			{
				auto out = std::ofstream{ partial, std::ios::binary | std::ios::trunc };
				out.write(aDocument.data(), static_cast<std::streamsize>(aDocument.size()));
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
		return write_private_file(aFolder, core::antigravity_settings_file, core::antigravity_settings_document(), "settings.json.bpr-partial")
			&& write_private_file(aFolder, core::antigravity_review_agent_file, core::antigravity_review_agent_document(), "agent.md.bpr-partial")
			&& write_private_file(aFolder, core::antigravity_review_search_agent_file, core::antigravity_review_search_agent_document(), "agent.md.bpr-partial");
	}
} // namespace bpr::application
