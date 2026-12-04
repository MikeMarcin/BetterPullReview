#include "bpr/application/antigravity_settings_folder.hpp"

#include "bpr/core/antigravity_review_scope.hpp"

#include <algorithm>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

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

	auto antigravity_launch_began(const std::filesystem::path& aFolder) -> std::optional<std::filesystem::file_time_type>
	{
		auto       error  = std::error_code{ };
		const auto file   = aFolder / std::filesystem::path{ std::string{ core::antigravity_settings_file } };
		const auto status = std::filesystem::symlink_status(file, error);
		if (error || !std::filesystem::is_regular_file(status)) {
			return std::nullopt;
		}
		const auto written = std::filesystem::last_write_time(file, error);
		return error ? std::nullopt : std::optional{ written };
	}

	auto read_antigravity_start_log(const std::filesystem::path& aFolder, const std::filesystem::file_time_type aSince) -> core::antigravity_start_log_facts
	{
		const auto phrases = core::antigravity_start_log_phrases_of();
		auto       facts   = core::antigravity_start_log_facts{ };
		auto       error   = std::error_code{ };
		const auto logs    = aFolder / std::filesystem::path{ std::string{ phrases.Folder } };
		const auto status  = std::filesystem::symlink_status(logs, error);
		if (error || !std::filesystem::is_directory(status)) {
			return facts;
		}
		auto found = std::vector<std::pair<std::filesystem::file_time_type, std::filesystem::path>>{ };
		for (auto it = std::filesystem::directory_iterator{ logs, error }; !error && it != std::filesystem::directory_iterator{ }; it.increment(error)) {
			const auto name = it->path().filename().string();
			if (!name.starts_with(phrases.Prefix) || !name.ends_with(phrases.Suffix)) {
				continue;
			}
			auto       entryError = std::error_code{ };
			const auto kind       = it->symlink_status(entryError);
			if (entryError || !std::filesystem::is_regular_file(kind)) {
				continue;
			}
			const auto written = std::filesystem::last_write_time(it->path(), entryError);
			if (!entryError && written >= aSince) {
				found.emplace_back(written, it->path());
			}
		}
		// The newest first, at most the bound.
		std::ranges::sort(found, std::ranges::greater{ }, &std::pair<std::filesystem::file_time_type, std::filesystem::path>::first);
		if (found.size() > maximum_antigravity_start_logs) {
			found.resize(maximum_antigravity_start_logs);
		}
		auto text = std::string{ };
		for (const auto& [written, path] : found) {
			auto in = std::ifstream{ path, std::ios::binary };
			if (!in) {
				continue;
			}
			facts.Written = true;
			text.assign(maximum_antigravity_start_log_bytes, '\0');
			in.read(text.data(), static_cast<std::streamsize>(text.size()));
			text.resize(static_cast<std::size_t>(std::max<std::streamsize>(in.gcount(), 0)));
			for (auto from = std::size_t{ 0U }; from < text.size();) {
				const auto end           = std::min(text.find('\n', from), text.size());
				const auto line          = std::string_view{ text }.substr(from, end - from);
				from                     = end + 1U;
				const auto agentFellBack = line.find(phrases.AgentNotFound) != std::string_view::npos;
				facts.AgentFellBack      = facts.AgentFellBack || agentFellBack;
				facts.FolderFellBack     = facts.FolderFellBack || line.find(phrases.FolderUnresolved) != std::string_view::npos
					|| (!agentFellBack && line.find(phrases.FellBack) != std::string_view::npos);
				facts.SettingsNotLoaded = facts.SettingsNotLoaded || line.find(phrases.SettingsNotLoaded) != std::string_view::npos;
				facts.AgentLoaded       = facts.AgentLoaded || line.find(phrases.AgentLoaded) != std::string_view::npos;
			}
		}
		// What was read is cleared before the facts leave.
		std::ranges::fill(text, '\0');
		return facts;
	}

	auto observe_antigravity_start_log(const std::filesystem::path& aFolder, const std::filesystem::file_time_type aSince, const core::antigravity_qualification& aRecord,
									   const std::chrono::milliseconds aWait) -> core::antigravity_start_log_facts
	{
		const auto deadline = std::chrono::steady_clock::now() + aWait;
		while (true) {
			const auto facts   = read_antigravity_start_log(aFolder, aSince);
			const auto settled = facts.FolderFellBack || facts.SettingsNotLoaded || facts.AgentFellBack || !core::admit_antigravity_start(aRecord, facts, std::nullopt);
			if (settled || std::chrono::steady_clock::now() >= deadline) {
				return facts;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds{ 50 });
		}
	}
} // namespace bpr::application
