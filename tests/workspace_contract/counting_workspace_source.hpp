#ifndef BPR_TESTS_WORKSPACE_CONTRACT_COUNTING_WORKSPACE_SOURCE_HPP
#define BPR_TESTS_WORKSPACE_CONTRACT_COUNTING_WORKSPACE_SOURCE_HPP

/// \file
/// \brief [[BPR-2593]]. A workspace source that counts what the product reads
/// through it: roots opened, directories listed and working files read (a
/// `.gitignore` or `.gitattributes` is rules, not material, and is not
/// counted). With `Blind` set it hides every stat Git records, as a source
/// that does not observe them would, so no index entry can vouch.

#include "bpr/application/workspace_source_port.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::tests::workspace_contract {
	struct workspace_reads
	{
		std::size_t              Opens = 0;
		std::size_t              Lists = 0;
		std::vector<std::string> Files;
		std::uint64_t            Bytes = 0;
	};

	class counting_workspace_source final : public application::workspace_source_port
	{
	public:
		explicit counting_workspace_source(application::workspace_source_port& aInner, const bool aBlind = false)
			: Inner{ aInner }
			, Blind{ aBlind }
		{
		}

		auto open(const std::string_view aLocation, const std::stop_token aStop)
			-> std::expected<std::unique_ptr<application::workspace_root_session>, application::workspace_failure> override
		{
			++Reads.Opens;
			auto opened = Inner.open(aLocation, aStop);
			if (!opened) {
				return std::unexpected{ opened.error() };
			}
			return std::make_unique<session>(std::move(*opened), *this);
		}

		workspace_reads Reads;

	private:
		class session final : public application::workspace_root_session
		{
		public:
			session(std::unique_ptr<application::workspace_root_session> aInner, counting_workspace_source& aOwner)
				: Inner{ std::move(aInner) }
				, Owner{ aOwner }
			{
			}

			[[nodiscard]] auto observation() const -> const core::workspace_root_observation& override { return Inner->observation(); }
			auto               verify(const std::stop_token aStop) -> std::expected<core::workspace_verification, application::workspace_failure> override { return Inner->verify(aStop); }
			auto               list(const std::string_view aDirectory, const std::stop_token aStop)
				-> std::expected<std::vector<application::workspace_entry_observation>, application::workspace_failure> override
			{
				++Owner.Reads.Lists;
				auto listed = Inner->list(aDirectory, aStop);
				if (listed && Owner.Blind) {
					for (auto& entry : *listed) {
						entry.GitStat.reset();
					}
				}
				return listed;
			}
			auto stat(const std::string_view aPath, const std::stop_token aStop) -> std::expected<application::workspace_entry_observation, application::workspace_failure> override
			{
				auto observed = Inner->stat(aPath, aStop);
				if (observed && Owner.Blind) {
					observed->GitStat.reset();
				}
				return observed;
			}
			auto read(const std::string_view aPath, const std::uint64_t aMaximumBytes, const application::workspace_chunk_sink& aSink, const std::stop_token aStop)
				-> std::expected<application::workspace_read_observation, application::workspace_failure> override
			{
				const auto name = aPath.substr(aPath.find_last_of('/') == std::string_view::npos ? 0U : aPath.find_last_of('/') + 1U);
				auto       read = Inner->read(aPath, aMaximumBytes, aSink, aStop);
				if (name != ".gitignore" && name != ".gitattributes") {
					Owner.Reads.Files.emplace_back(aPath);
					Owner.Reads.Bytes += read ? read->BytesRead : 0U;
				}
				return read;
			}
			auto read_link(const std::string_view aPath, const std::stop_token aStop) -> std::expected<std::string, application::workspace_failure> override
			{
				Owner.Reads.Files.emplace_back(aPath);
				return Inner->read_link(aPath, aStop);
			}
			auto read_git(const application::workspace_git_area aArea, const std::string_view aPath, const std::uint64_t aMaximumBytes, const std::stop_token aStop)
				-> std::expected<std::vector<std::uint8_t>, application::workspace_failure> override
			{
				return Inner->read_git(aArea, aPath, aMaximumBytes, aStop);
			}
			auto read_git_file(const application::workspace_git_area aArea, const std::string_view aPath, const std::uint64_t aMaximumBytes, const std::stop_token aStop)
				-> std::expected<application::workspace_git_file, application::workspace_failure> override
			{
				auto read = Inner->read_git_file(aArea, aPath, aMaximumBytes, aStop);
				if (read && Owner.Blind) {
					read->File.GitStat.reset();
				}
				return read;
			}

		private:
			std::unique_ptr<application::workspace_root_session> Inner;
			counting_workspace_source&                           Owner;
		};

		application::workspace_source_port& Inner;
		bool                                Blind = false;
	};
}

#endif
