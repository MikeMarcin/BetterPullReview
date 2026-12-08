#include "../../src/adapters/git/src/git_process_output.hpp"
#include "../support/scratch_directory.hpp"
#include "../support/test_expectation.hpp"
#include "bpr/adapters/git/agent_workspace_ownership.hpp"
#include "bpr/adapters/git/installed_git_process.hpp"
#include "windows_system_root.hpp"

#include <QByteArray>
#include <QCoreApplication>

#if defined(_WIN32)
	#include <fcntl.h>
	#include <io.h>
	#include <windows.h>
#endif
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#if defined(Q_OS_UNIX)
	#include <fcntl.h>
	#include <sys/file.h>
	#include <sys/stat.h>
	#include <sys/types.h>
	#include <unistd.h>

	#include "bpr/platform/durable_volume_identity.hpp"
#endif

namespace {
	namespace application = bpr::application;
	namespace core        = bpr::core;
	namespace git_adapter = bpr::adapters::git;

	/// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24. The
	/// workspace checkpoint a move stops at, as a kill would: the exception
	/// leaves every file as it was at that step, and the test then drops the
	/// adapter, as a restart does, and lets a fresh one recover.
	std::string workspace_crash_at;
	class simulated_workspace_crash final : public std::runtime_error
	{
	public:
		simulated_workspace_crash()
			: std::runtime_error{ "simulated crash at a workspace checkpoint" }
		{ }
	};
}

namespace bpr::adapters::git {
	void installed_workspace_checkpoint(const std::string_view aName)
	{
		if (!workspace_crash_at.empty() && aName == workspace_crash_at) {
			workspace_crash_at.clear();
			throw simulated_workspace_crash{ };
		}
	}
	auto installed_workspace_migration_io(const std::string_view aOperation, const std::size_t aRequested) -> std::optional<std::size_t>
	{
		static_cast<void>(aOperation);
		return aRequested;
	}
}

namespace {
	namespace application = bpr::application;
	namespace core        = bpr::core;
	namespace git_adapter = bpr::adapters::git;

	inline constexpr std::string_view sha1_commit_hex = "826bb464b84352d60b3d7c56481a599a838d998d";
	inline constexpr std::string_view sha1_tree_hex   = "4ce9ffbf7ccd31debb0a343022131f0fde64e35d";
	inline constexpr std::string_view sha1_pack_hex   = "e248b08f09a75116fdb2397c928a84f6a93f6c34";
	inline constexpr std::string_view raw_git_diagnostic
		= "fatal: could not materialize /tmp/bpr-agent-workspace from "
		  "https://fixture-token@remote.invalid/owner/repo.git\n";
	inline constexpr std::string_view redacted_git_diagnostic
		= "fatal: could not materialize /tmp/bpr-agent-workspace from "
		  "<redacted-url>\n";
	inline constexpr std::string_view sha256_tree_hex = "d1b1a86a6b5182208ff0345ff6f64d9c48b9d058e0e8a88fbaefcf192384aa8d";
	inline constexpr std::string_view sha256_pack_hex = "3e3468388a66c6475d2c1fdb8fb7286bc0ae1f934b6352358cc98e4e5e823b69";

	class recording_blob_sink final
		: public application::git_blob_materialization_sink
	{
	public:
		auto accept(
			const application::git_blob_id&  aBlob,
			const std::span<const std::byte> aBytes) -> void override
		{
			Blob = aBlob;
			Bytes.clear();
			Bytes.reserve(aBytes.size());
			std::ranges::transform(
				aBytes,
				std::back_inserter(Bytes),
				[](const std::byte aByte) {
					return std::to_integer<std::uint8_t>(aByte);
				});
		}

		std::optional<application::git_blob_id> Blob;
		std::vector<std::uint8_t>               Bytes;
	};

	class recording_changed_entry_sink final : public application::git_changed_entry_sink
	{
	public:
		auto accept(const application::git_changed_entry& aEntry) -> bool override
		{
			Entries.push_back(aEntry);
			return true;
		}

		std::vector<application::git_changed_entry> Entries;
	};

	inline constexpr std::array<std::uint8_t, 230U> sha1_pack{
		0x50,
		0x41,
		0x43,
		0x4b,
		0x00,
		0x00,
		0x00,
		0x02,
		0x00,
		0x00,
		0x00,
		0x03,
		0x97,
		0x0b,
		0x78,
		0x9c,
		0x95,
		0xcb,
		0xc1,
		0x0a,
		0x02,
		0x21,
		0x10,
		0x80,
		0xe1,
		0xbb,
		0x4f,
		0x31,
		0xf7,
		0x20,
		0x74,
		0x35,
		0xdb,
		0x85,
		0x58,
		0xa2,
		0x4b,
		0xd7,
		0xe8,
		0x0d,
		0x46,
		0x1d,
		0x69,
		0xc0,
		0x5d,
		0xc5,
		0xa6,
		0xa8,
		0xb7,
		0xaf,
		0x1e,
		0xa1,
		0xff,
		0xfc,
		0xfd,
		0xd2,
		0x89,
		0xc0,
		0x45,
		0x9a,
		0x72,
		0x0e,
		0x79,
		0x1f,
		0x63,
		0xb2,
		0x26,
		0x51,
		0x08,
		0x1a,
		0xad,
		0xb3,
		0x7a,
		0x18,
		0x8c,
		0x35,
		0x59,
		0xe7,
		0x44,
		0xde,
		0x91,
		0xdd,
		0x25,
		0x85,
		0x0f,
		0xb9,
		0xd5,
		0x0e,
		0xa7,
		0xcb,
		0x15,
		0x0e,
		0xa1,
		0xf5,
		0x23,
		0xbd,
		0x70,
		0x69,
		0x85,
		0xb6,
		0xbc,
		0x3e,
		0xb1,
		0x70,
		0x9a,
		0x61,
		0x72,
		0xde,
		0x8f,
		0x6e,
		0xd4,
		0x1a,
		0x36,
		0xfa,
		0x9b,
		0x8a,
		0x75,
		0x59,
		0x58,
		0x84,
		0xfe,
		0x79,
		0xd4,
		0x8f,
		0xf2,
		0x7a,
		0x17,
		0x2c,
		0x85,
		0x12,
		0x9c,
		0x59,
		0x20,
		0x62,
		0xc3,
		0xc0,
		0x85,
		0xe5,
		0x0d,
		0xad,
		0xd7,
		0x40,
		0xea,
		0x03,
		0x67,
		0xd5,
		0x39,
		0x11,
		0xa5,
		0x02,
		0x78,
		0x9c,
		0x33,
		0x34,
		0x30,
		0x30,
		0x33,
		0x31,
		0x51,
		0x28,
		0x28,
		0xca,
		0x4f,
		0x4a,
		0xd5,
		0x2b,
		0xa9,
		0x28,
		0x61,
		0xb8,
		0xc5,
		0xe3,
		0xb7,
		0xe3,
		0xe6,
		0x92,
		0x5e,
		0x71,
		0x29,
		0xe3,
		0x70,
		0x6f,
		0x0b,
		0xf6,
		0xa0,
		0x87,
		0xcd,
		0x1a,
		0xe9,
		0x81,
		0x00,
		0xe4,
		0xb2,
		0x0c,
		0xc7,
		0x36,
		0x78,
		0x9c,
		0x2b,
		0x28,
		0xca,
		0x4f,
		0x4a,
		0xe5,
		0x02,
		0x00,
		0x08,
		0x96,
		0x02,
		0x23,
		0xe2,
		0x48,
		0xb0,
		0x8f,
		0x09,
		0xa7,
		0x51,
		0x16,
		0xfd,
		0xb2,
		0x39,
		0x7c,
		0x92,
		0x8a,
		0x84,
		0xf6,
		0xa9,
		0x3f,
		0x6c,
		0x34,
	};

	auto require(const bool aCondition, const std::string_view aMessage) -> void
	{
		bpr::tests::expect(aCondition, aMessage);
	}

	class temporary_root final
	{
	public:
		explicit temporary_root(const std::string_view aLabel)
		{
			// [[BPR-1128]], [[BPR-1138]]. Made at a name nothing had, owner-private from creation.
			Path = bpr::tests::make_scratch_directory("bpr-" + std::string{ aLabel });
			// [[BPR-1121]]. Removed again if the rest of construction fails.
			auto made = bpr::tests::scratch_guard{ Path };
			std::filesystem::permissions(
				Path,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace);
			Path = std::filesystem::canonical(Path);
			made.release();
		}

		temporary_root(const temporary_root&)                    = delete;
		auto operator=(const temporary_root&) -> temporary_root& = delete;

		~temporary_root()
		{
			std::error_code error;
			std::filesystem::remove_all(Path, error);
		}

		std::filesystem::path Path;
	};

	class scoped_environment final
	{
	public:
		scoped_environment()                          = default;
		scoped_environment(const scoped_environment&) = delete;
		auto operator=(const scoped_environment&)
			-> scoped_environment& = delete;

		~scoped_environment()
		{
			for (auto entry = Saved.rbegin(); entry != Saved.rend(); ++entry) {
				if (entry->WasSet) {
					static_cast<void>(
						qputenv(entry->Name.constData(), entry->Value));
				} else {
					static_cast<void>(
						qunsetenv(entry->Name.constData()));
				}
			}
		}

		auto set(
			const char*       aName,
			const QByteArray& aValue) -> void
		{
			Saved.push_back({
				.Name   = QByteArray{ aName },
				.WasSet = qEnvironmentVariableIsSet(aName),
				.Value  = qgetenv(aName),
			});
			require(qputenv(aName, aValue), "set hostile parent environment");
		}

		auto set(
			const char*                  aName,
			const std::filesystem::path& aValue) -> void
		{
			set(aName, QByteArray::fromStdString(aValue.string()));
		}

	private:
		struct saved_value
		{
			QByteArray Name;
			bool       WasSet = false;
			QByteArray Value;
		};

		std::vector<saved_value> Saved;
	};

	auto write_bytes(
		const std::filesystem::path&     aPath,
		const std::span<const std::byte> aBytes) -> void
	{
		std::ofstream output{ aPath, std::ios::binary | std::ios::trunc };
		require(static_cast<bool>(output), "open fixture file");
		output.write(
			reinterpret_cast<const char*>(aBytes.data()),
			static_cast<std::streamsize>(aBytes.size()));
		output.close();
		require(static_cast<bool>(output), "write fixture file");
		std::filesystem::permissions(
			aPath,
			std::filesystem::perms::owner_read
				| std::filesystem::perms::owner_write,
			std::filesystem::perm_options::replace);
	}

	auto write_text(
		const std::filesystem::path& aPath,
		const std::string_view       aText) -> void
	{
		write_bytes(aPath, std::as_bytes(std::span{ aText }));
	}

	auto write_executable_canary(
		const std::filesystem::path& aPath,
		const std::filesystem::path& aMarker,
		const std::string_view       aLabel) -> void
	{
		// The canary has two jobs: make the policy directory non-empty, which
		// the adapter must refuse before Git runs, and record an invocation
		// if Git ever does run it. On Windows the file is written the same
		// way without the mode bits; the adapter's refusal needs only the
		// entry, and a hook Git cannot execute records nothing, which is the
		// expected count (BPR-0437).
		write_text(
			aPath,
			"#!/bin/sh\n"
			"printf '%s\\n' '"
				+ std::string{ aLabel }
				+ "' >> '" + aMarker.string() + "'\n"
												"exit 91\n");
#if defined(Q_OS_UNIX)
		std::filesystem::permissions(
			aPath,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
#endif
	}

	[[nodiscard]] auto read_text(
		const std::filesystem::path& aPath) -> std::string
	{
		std::ifstream input{ aPath, std::ios::binary };
		return {
			std::istreambuf_iterator<char>{ input },
			std::istreambuf_iterator<char>{ }
		};
	}

	// The retained workspace owner keeps a DELETE-capable journal handle.
	// A Windows fixture observer must share delete access with that owner.
	[[nodiscard]] auto read_fixture_journal(const std::filesystem::path& aPath) -> std::string
	{
#if defined(_WIN32)
		const auto opened = ::CreateFileW(aPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		require(opened != INVALID_HANDLE_VALUE, "open the retained fixture journal for reading");
		const auto handle = std::unique_ptr<void, decltype(&::CloseHandle)>{ opened, &::CloseHandle };
		auto       length = LARGE_INTEGER{ };
		require(::GetFileSizeEx(handle.get(), &length) != FALSE && length.QuadPart > 0 && length.QuadPart <= 128U * 1024U + 2U, "the fixture journal is bounded");
		auto result = std::string(static_cast<std::size_t>(length.QuadPart), '\0');
		auto count  = DWORD{ };
		require(::ReadFile(handle.get(), result.data(), static_cast<DWORD>(result.size()), &count, nullptr) != FALSE && count == result.size(), "read the retained fixture journal");
		return result;
#else
		return read_text(aPath);
#endif
	}

	void write_fixture_journal(const std::filesystem::path& aPath, const std::string_view aText)
	{
#if defined(_WIN32)
		const auto opened = ::CreateFileW(aPath.c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		require(opened != INVALID_HANDLE_VALUE, "open the retained fixture journal for writing");
		const auto handle = std::unique_ptr<void, decltype(&::CloseHandle)>{ opened, &::CloseHandle };
		require(aText.size() <= 128U * 1024U + 2U, "the fixture journal write is bounded");
		auto count = DWORD{ };
		require(::WriteFile(handle.get(), aText.data(), static_cast<DWORD>(aText.size()), &count, nullptr) != FALSE && count == aText.size() && ::SetEndOfFile(handle.get()) != FALSE,
				"replace the bytes of the retained fixture journal");
#else
		write_text(aPath, aText);
#endif
	}

	[[nodiscard]] auto make_operation(
		const std::uint8_t aValue) -> application::git_operation_identity
	{
		application::git_operation_identity result{ };
		result.Bytes.fill(aValue);
		return result;
	}

	[[nodiscard]] auto make_scope(
		const std::uint8_t aValue)
		-> application::git_pull_request_scope_identity
	{
		application::git_pull_request_scope_identity result{ };
		result.Bytes.fill(aValue);
		return result;
	}

	template <typename Identity>
	[[nodiscard]] auto core_identity(const std::uint8_t aValue) -> Identity
	{
		auto bytes = std::array<std::uint8_t, 32U>{ };
		bytes.fill(aValue);
		return Identity{ bytes };
	}

	[[nodiscard]] auto workspace_authority() -> core::pull_request_authority
	{
		return {
			.Profile         = core::host_profile_id{ 1U },
			.ProfileRevision = core::github_profile_revision{ 1U },
			.Host            = core::git_host_id{ 1U },
			.HostAuthority   = core_identity<core::host_authority_fingerprint>(1U),
			.Account         = core::github_account_id{ 1U },
			.Viewer          = core::github_viewer_actor_id{ 1U },
			.Repository      = core::repository_id{ 1U },
			.Cache           = core_identity<core::repository_cache_scope_id>(2U),
			.PullRequest     = core::pull_request_id{ 1U },
			.Number          = core::pull_request_number{ 1U },
			.Scope           = core_identity<core::pull_request_authority_scope_id>(3U),
		};
	}

	[[nodiscard]] constexpr auto nibble(
		const char aValue) -> std::uint8_t
	{
		return aValue <= '9'
			? static_cast<std::uint8_t>(aValue - '0')
			: static_cast<std::uint8_t>(aValue - 'a' + 10);
	}

	template <typename Object>
	[[nodiscard]] auto object(
		const std::string_view                aText,
		const application::git_hash_algorithm aAlgorithm) -> Object
	{
		Object result{ .Algorithm = aAlgorithm };
		for (std::size_t index = 0; index < aText.size() / 2U; ++index) {
			result.Digest[index] = static_cast<std::uint8_t>(
				static_cast<std::uint8_t>(nibble(aText[index * 2U]) << 4U)
				| nibble(aText[index * 2U + 1U]));
		}
		require(application::valid(result), "valid fixture object");
		return result;
	}

	[[nodiscard]] auto repository_path(
		const std::filesystem::path& aRoot,
		const char                   aDigit) -> std::filesystem::path
	{
		return aRoot / "repositories" / "v1"
			/ (std::string(64U, aDigit) + ".git");
	}

	auto fake_log_invocation(const QStringList& aArguments) -> void
	{
		const auto home = qEnvironmentVariable("HOME");
		if (home.isEmpty()) {
			return;
		}
		const auto log = std::filesystem::path{ home.toStdString() }.parent_path()
			/ "invocations.log";
		// Binary, like every other fixture write: the assertions search for
		// exact `\n`-terminated records (BPR-0437).
		std::ofstream output{ log, std::ios::app | std::ios::binary };
		output << "BEGIN\n";
		output << "cwd="
			   << QDir::toNativeSeparators(QDir::currentPath()).toStdString()
			   << '\n';
		for (const auto& argument : aArguments) {
			output << "arg=" << argument.toStdString() << '\n';
		}
		auto environment = QProcessEnvironment::systemEnvironment();
		auto names       = environment.keys();
		std::sort(names.begin(), names.end());
		for (const auto& name : names) {
			output << "env=" << name.toStdString() << "="
				   << environment.value(name).toStdString() << '\n';
		}
		output << "END\n";
	}

	[[nodiscard]] auto fake_isolation_root()
		-> std::filesystem::path
	{
		const auto home = qEnvironmentVariable("HOME");
		return home.isEmpty()
			? std::filesystem::path{ }
			: std::filesystem::path{ home.toStdString() }.parent_path();
	}

	[[nodiscard]] auto fake_repository(
		const QStringList& aArguments) -> std::filesystem::path
	{
		for (const auto& argument : aArguments) {
			if (argument.startsWith("--git-dir=")) {
				return {
					argument.sliced(
								static_cast<qsizetype>(
									std::string_view{ "--git-dir=" }.size()))
						.toStdString()
				};
			}
		}
		return { };
	}

	[[nodiscard]] auto read_standard_input() -> std::string
	{
		std::string             result;
		std::array<char, 4096U> buffer{ };
		for (;;) {
			std::cin.read(
				buffer.data(),
				static_cast<std::streamsize>(buffer.size()));
			const auto count = std::cin.gcount();
			if (count > 0) {
				result.append(
					buffer.data(),
					static_cast<std::size_t>(count));
				if (result.starts_with("BPR_SLOW_INPUT:")) {
					std::this_thread::sleep_for(
						std::chrono::milliseconds{ 1 });
				}
			}
			if (count != static_cast<std::streamsize>(buffer.size())) {
				break;
			}
		}
		return result;
	}

	[[nodiscard]] auto split_nul(
		const std::string_view aInput) -> std::vector<std::string>
	{
		std::vector<std::string> fields;
		std::size_t              offset = 0U;
		while (offset < aInput.size()) {
			const auto end = aInput.find('\0', offset);
			if (end == std::string_view::npos) {
				break;
			}
			fields.emplace_back(aInput.substr(offset, end - offset));
			offset = end + 1U;
		}
		return fields;
	}

	[[nodiscard]] auto fake_refs(
		const std::filesystem::path& aRepository)
		-> std::map<std::string, std::string>
	{
		std::map<std::string, std::string> refs;
		std::ifstream                      input{ aRepository / "fake-refs" };
		std::string                        ref;
		std::string                        oid;
		while (input >> ref >> oid) {
			refs.emplace(std::move(ref), std::move(oid));
		}
		return refs;
	}

	auto write_fake_refs(
		const std::filesystem::path&              aRepository,
		const std::map<std::string, std::string>& aRefs) -> void
	{
		std::ofstream output{
			aRepository / "fake-refs",
			std::ios::trunc
		};
		for (const auto& [ref, oid] : aRefs) {
			output << ref << ' ' << oid << '\n';
		}
	}

	[[nodiscard]] auto fake_update_refs(
		const std::filesystem::path& aRepository,
		const std::string_view       aInput) -> int
	{
		auto       refs   = fake_refs(aRepository);
		const auto fields = split_nul(aInput);
		if (fields.empty() || fields.front() != "start") {
			return 2;
		}
		for (std::size_t index = 1U; index < fields.size();) {
			if (fields[index] == "prepare" || fields[index] == "commit") {
				++index;
				continue;
			}
			const auto separator = fields[index].find(' ');
			if (separator == std::string::npos) {
				return 2;
			}
			const auto verb = fields[index].substr(0U, separator);
			const auto ref  = fields[index].substr(separator + 1U);
			if (verb == "create") {
				if (index + 1U >= fields.size() || refs.contains(ref)) {
					return 3;
				}
				refs[ref] = fields[index + 1U];
				index += 2U;
			} else if (verb == "update") {
				if (
					index + 2U >= fields.size()
					|| !refs.contains(ref)
					|| refs[ref] != fields[index + 2U]) {
					return 3;
				}
				refs[ref] = fields[index + 1U];
				index += 3U;
			} else if (verb == "delete") {
				if (
					index + 1U >= fields.size()
					|| !refs.contains(ref)
					|| refs[ref] != fields[index + 1U]) {
					return 3;
				}
				refs.erase(ref);
				index += 2U;
			} else {
				return 2;
			}
		}
		write_fake_refs(aRepository, refs);
		std::cout << "start: ok\nprepare: ok\ncommit: ok\n";
		return 0;
	}

	[[nodiscard]] auto fake_git(
		const QStringList&           aArguments,
		const std::filesystem::path& aExecutable) -> int
	{
		fake_log_invocation(aArguments);
		if (aArguments == QStringList{ "--exec-path" }) {
			if (
				std::filesystem::exists(
					aExecutable.parent_path()
					/ "fail-bootstrap-exec-path")) {
				std::cerr << raw_git_diagnostic;
				return 128;
			}
			std::cout
				<< aExecutable.parent_path().string()
				<< '\n';
			return 0;
		}
		if (aArguments == QStringList{ "--version" }) {
			std::cout << "git version 2.50.1\n";
			return 0;
		}
		const auto retainedProbe = aExecutable.parent_path() / "retained-inspection-input";
		if (std::filesystem::exists(retainedProbe)) {
			if (aArguments.contains("rev-list")) {
				// The old full-history command exceeds its unchanged 64 MiB bound.
				const auto chunk = std::string(1024U * 1024U, 'a');
				for (unsigned index = 0U; index < 65U; ++index) {
					std::cout << chunk;
				}
				return 0;
			}
			// The listing every workspace command is isolated by: no keys.
			if (aArguments.contains("config") && aArguments.contains("--list")) {
				return 0;
			}
			const auto input = std::string{ std::istreambuf_iterator<char>{ std::cin }, std::istreambuf_iterator<char>{ } };
			if (!aArguments.contains("cat-file") || !aArguments.contains("--batch-check=%(objecttype)") || input != read_text(retainedProbe)) {
				return 128;
			}
			std::cout << "commit\ntree\ncommit\ntree\ncommit\ntree\n";
			return 0;
		}
		if (aArguments.contains("init")) {
			const auto repository = std::filesystem::path{ aArguments.back().toStdString() };
			std::filesystem::create_directories(repository / "objects");
			std::filesystem::create_directories(repository / "refs");
			std::filesystem::permissions(
				repository,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace);
			write_text(repository / "config", "");
			write_text(repository / "HEAD", "");
			if (
				std::filesystem::exists(
					fake_isolation_root()
					/ "fail-capability-probe-after-init")) {
				return 91;
			}
			return 0;
		}

		const auto repository = fake_repository(aArguments);
		if (aArguments.contains("index-pack")) {
			const auto input = read_standard_input();
			if (
				std::filesystem::exists(
					fake_isolation_root()
					/ "block-capability-probe-index-pack")) {
				write_text(
					fake_isolation_root()
						/ "capability-probe-block-started",
					"started");
				std::this_thread::sleep_for(std::chrono::seconds{ 20 });
				return 93;
			}
			if (
				std::filesystem::exists(
					fake_isolation_root()
					/ "fail-capability-probe-index-pack")) {
				return 92;
			}
			if (input.starts_with("BPR_BIG_OUTPUT")) {
				std::cout << std::string(2048U, 'x');
				return 0;
			}
			if (input.starts_with("BPR_BIG_ERROR")) {
				std::cerr << std::string(20U * 1024U, 'x');
				return 0;
			}
			if (input.starts_with("BPR_ERROR_AT_LIMIT")) {
				std::cerr << std::string(16U * 1024U, 'x');
				return 128;
			}
			if (input.starts_with("BPR_ERROR_OVER_LIMIT")) {
				std::cerr << std::string(16U * 1024U + 1U, 'x');
				return 128;
			}
			if (input.starts_with("BPR_ERROR_REDACTION_EXPANSION")) {
				for (auto index = 0U; index < 3000U; ++index) {
					std::cerr << "a:// ";
				}
				return 128;
			}
			if (input.starts_with("BPR_FAIL_MESSAGE")) {
				std::cerr << raw_git_diagnostic;
				return 128;
			}
			if (input.starts_with("BPR_REMOTE_SHAPES")) {
				std::cerr
					<< "fatal: local /tmp/user@host:dir/pack-f041bc5e.pack "
					   "remains diagnostic\n"
					   "fatal: fallback remote "
					   "git@remote.invalid:owner/repo.git denied\n"
					   "fatal: local reflog HEAD@{1} remains diagnostic\n";
				return 128;
			}
			if (input.starts_with("BPR_QUIET_ERROR")) {
				std::cerr << "note: accepted exit still wrote here\n";
				return 0;
			}
			if (input.starts_with("BPR_EXIT_ONE_ERROR")) {
				// The accepted BPR-0846 exit, with the exact pack line, but
				// something on standard error (BPR-0851).
				std::cout << "pack\t" << sha1_pack_hex << '\n';
				std::cerr << "warning: accepted exit one still wrote here\n";
				return 1;
			}
			if (input.starts_with("BPR_MALFORMED")) {
				std::cout << "pack\tinvalid\n";
				return 0;
			}
			if (input.starts_with("BPR_BLOCK")) {
#if defined(Q_OS_UNIX)
				const auto child = ::fork();
				if (child == 0) {
					std::this_thread::sleep_for(
						std::chrono::milliseconds{ 1500 });
					const auto marker = std::filesystem::path{
						qEnvironmentVariable("HOME").toStdString()
					}
											.parent_path()
						/ "descendant-survived";
					write_text(marker, "survived");
					::_exit(0);
				}
#endif
				// [[BPR-1115]]. The inherited-handle row waits for this before it
				// looks at what the running Git holds.
				write_text(fake_isolation_root() / "block-started", "started");
				std::this_thread::sleep_for(std::chrono::seconds{ 20 });
				return 0;
			}
			if (input.starts_with("BPR_SLOW_INPUT:")) {
				const auto newline = input.find('\n');
				if (newline == std::string::npos) {
					return 4;
				}
				const auto expected = static_cast<std::size_t>(
					std::stoull(input.substr(15U, newline - 15U)));
				if (expected != input.size()) {
					return 4;
				}
			}
			const auto sha256 = read_text(repository / "config").find("sha256")
				!= std::string::npos;
			const auto packIdentity  = sha256 ? sha256_pack_hex : sha1_pack_hex;
			const auto packDirectory = repository / "objects" / "pack";
			std::filesystem::create_directories(packDirectory);
			std::filesystem::permissions(
				packDirectory,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace);
			write_text(
				packDirectory
					/ ("pack-" + std::string{ packIdentity } + ".pack"),
				input);
			write_text(
				packDirectory
					/ ("pack-" + std::string{ packIdentity } + ".idx"),
				"fixture-index");
			std::cout << "pack\t"
					  << packIdentity
					  << '\n';
			return 0;
		}
		if (aArguments.contains("cat-file")) {
			const auto input = read_standard_input();
			if (std::ranges::any_of(
					aArguments,
					[](const QString& aArgument) {
						return aArgument.startsWith("--batch-check=");
					})) {
				if (input.empty() || input.back() != '\n') {
					return 4;
				}
				const auto overrideOutput = fake_isolation_root() / "commit-inspection-output";
				if (std::filesystem::exists(overrideOutput)) {
					std::cout << read_text(overrideOutput);
					return 0;
				}
				auto names = std::string_view{ input };
				while (!names.empty()) {
					const auto end  = names.find('\n');
					const auto name = names.substr(0U, end);
					if (name.ends_with("^{tree}")) {
						std::cout << (name.size() == sha1_commit_hex.size() + 7U ? sha1_tree_hex : sha256_tree_hex) << " tree\n";
					} else {
						std::cout << name << (name.ends_with("^1") ? " missing\n" : " commit\n");
					}
					names.remove_prefix(end + 1U);
				}
			}
			return 0;
		}
		if (aArguments.contains("rev-parse")) {
			const auto sha256 = read_text(repository / "config").find("sha256")
				!= std::string::npos;
			std::cout << (sha256 ? sha256_tree_hex : sha1_tree_hex)
					  << '\n';
			return 0;
		}
		if (aArguments.contains("merge-base")) {
			if (aArguments.contains("--all")) {
				std::cout << read_text(fake_isolation_root() / "comparison-output");
			}
			return 0;
		}
		if (aArguments.contains("log") && aArguments.contains("--no-walk") && aArguments.contains("--format=%ct")) {
			std::cout << read_text(fake_isolation_root() / "committer-output");
			return 0;
		}
		if (aArguments.contains("fsck")) {
			// A broken closure: findings on standard output, nothing on
			// standard error, exit 2, as Git's fsck reports it (BPR-0852).
			if (std::filesystem::exists(fake_isolation_root() / "fsck-output")) {
				const auto output = read_text(fake_isolation_root() / "fsck-output");
				std::cout.write(output.data(), static_cast<std::streamsize>(output.size()));
				return 2;
			}
			return 0;
		}
		if (aArguments.contains("update-ref")) {
			return fake_update_refs(
				repository,
				read_standard_input());
		}
		if (aArguments.contains("for-each-ref")) {
			const auto refs  = fake_refs(repository);
			const auto ref   = aArguments.back().toStdString();
			const auto found = refs.find(ref);
			if (found != refs.end()) {
				std::cout << found->first << '\0' << found->second
						  << '\0' << '\n';
			}
			return 0;
		}
		if (aArguments.contains("diff-tree")) {
			const auto output = read_text(fake_isolation_root() / "rename-output");
			std::cout.write(
				output.data(),
				static_cast<std::streamsize>(output.size()));
			return 0;
		}
		return 9;
	}

	[[nodiscard]] auto make_adapter(
		const std::filesystem::path&                aExecutable,
		const std::filesystem::path&                aRoot,
		const std::optional<std::filesystem::path>& aRegistry = std::nullopt)
		-> std::unique_ptr<application::git_process_port>
	{
		auto made = git_adapter::make_installed_git_process(
			{
				.GitExecutable              = std::filesystem::canonical(aExecutable),
				.IsolationRoot              = std::filesystem::canonical(aRoot),
				.WindowsSystemRoot          = bpr::tests::git_contract::windows_system_root(),
				.WorkspaceOwnershipRegistry = aRegistry,
			});
		if (!made.has_value()) {
			const auto message = "construct installed Git adapter, failure="
				+ std::to_string(static_cast<unsigned int>(made.error().Code))
				+ " detail=[" + made.error().Detail + "]";
			require(false, message);
		}
		return std::move(*made);
	}

	[[nodiscard]] auto make_fake_git_executable(
		const std::filesystem::path& aRoot) -> std::filesystem::path
	{
		const auto directory = aRoot / "fake-exec";
		std::filesystem::create_directories(directory);
		std::filesystem::permissions(
			directory,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
		const auto executable = directory
#if defined(Q_OS_WIN)
			/ "git.exe";
#else
			/ "git";
#endif
		std::filesystem::copy_file(
			QCoreApplication::applicationFilePath().toStdString(),
			executable);
		std::filesystem::permissions(
			executable,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
#if defined(Q_OS_WIN)
		// The copy is launched through the adapter's own environment, whose
		// PATH is this directory and nothing else, so the shared Qt the copy
		// links has to travel with it: every DLL beside this executable —
		// put there after each link for the same reason — is copied beside
		// the fake (BPR-0437).
		const auto origin = std::filesystem::path{
			QCoreApplication::applicationDirPath().toStdString()
		};
		for (const auto& entry : std::filesystem::directory_iterator{ origin }) {
			if (entry.is_regular_file() && entry.path().extension() == ".dll") {
				std::filesystem::copy_file(
					entry.path(),
					directory / entry.path().filename(),
					std::filesystem::copy_options::overwrite_existing);
			}
		}
#endif
		return executable;
	}

	[[nodiscard]] auto run_fixture_git(
		const std::filesystem::path&    aRepository,
		const std::vector<std::string>& aArguments,
		const std::string_view          aInput          = { },
		const bool                      aExpectIdentity = true) -> std::string
	{
		QProcess process;
		process.setProgram(QString::fromStdString(BPR_TEST_GIT_EXECUTABLE));
		auto command = QStringList{
			QString::fromStdString(
				"--git-dir=" + aRepository.string())
		};
		for (const auto& argument : aArguments) {
			command.push_back(QString::fromStdString(argument));
		}
		process.setArguments(command);
		auto environment = QProcessEnvironment::systemEnvironment();
		environment.insert("GIT_CONFIG_NOSYSTEM", "1");
		environment.insert(
			"GIT_CONFIG_GLOBAL",
			QString::fromStdString(
				(aRepository.parent_path() / "fixture-global-config")
					.string()));
		environment.insert("GIT_ATTR_NOSYSTEM", "1");
		environment.insert("GIT_TERMINAL_PROMPT", "0");
		environment.insert("GIT_AUTHOR_NAME", "BetterPullReview Fixture");
		environment.insert(
			"GIT_AUTHOR_EMAIL",
			"fixture@betterpullreview.invalid");
		environment.insert(
			"GIT_AUTHOR_DATE",
			"2000-01-01T00:00:00+0000");
		environment.insert("GIT_COMMITTER_NAME", "BetterPullReview Fixture");
		environment.insert(
			"GIT_COMMITTER_EMAIL",
			"fixture@betterpullreview.invalid");
		environment.insert(
			"GIT_COMMITTER_DATE",
			"2000-01-01T00:00:00+0000");
		environment.insert("LC_ALL", "C");
		environment.insert("LANG", "C");
		process.setProcessEnvironment(environment);
		process.setWorkingDirectory(
			QString::fromStdString(aRepository.parent_path().string()));
		process.setProcessChannelMode(QProcess::SeparateChannels);
		process.start();
		require(
			process.waitForStarted(5000),
			"start local connectivity fixture Git");
		if (!aInput.empty()) {
			require(
				process.write(
					aInput.data(),
					static_cast<qint64>(aInput.size()))
					== static_cast<qint64>(aInput.size()),
				"write complete connectivity fixture input");
		}
		process.closeWriteChannel();
		require(
			process.waitForFinished(10000),
			"finish local connectivity fixture Git");
		const auto standardOutput = process.readAllStandardOutput();
		const auto standardError  = process.readAllStandardError();
		require(
			process.exitStatus() == QProcess::NormalExit
				&& process.exitCode() == 0
				&& standardError.isEmpty(),
			"local connectivity fixture Git succeeds silently");
		auto result = standardOutput.toStdString();
		if (!aExpectIdentity) {
			require(
				result.empty(),
				"local connectivity fixture mutation is silent");
			return { };
		}
		require(
			!result.empty() && result.back() == '\n'
				&& result.find('\n') == result.size() - 1U,
			"local connectivity fixture emits one object identity");
		result.pop_back();
		return result;
	}

	struct connectivity_fixture
	{
		std::string                Blob;
		std::string                NestedTree;
		std::string                RootTree;
		std::string                MissingParent;
		application::git_commit_id Base;
		application::git_commit_id Head;
	};

	struct rename_chain_fixture
	{
		application::git_commit_id Base;
		application::git_commit_id HeadOne;
		application::git_commit_id HeadTwo;
	};

	[[nodiscard]] auto make_connectivity_fixture(
		const std::filesystem::path&          aRepository,
		const application::git_hash_algorithm aAlgorithm)
		-> connectivity_fixture
	{
		const auto blob = run_fixture_git(
			aRepository,
			{ "hash-object", "-w", "--stdin" },
			"connected fixture blob\n");
		const auto nestedTree = run_fixture_git(
			aRepository,
			{ "mktree" },
			"100644 blob " + blob + "\tfile.txt\n");
		const auto rootTree = run_fixture_git(
			aRepository,
			{ "mktree" },
			"040000 tree " + nestedTree + "\tdirectory\n"
				+ "100755 blob " + blob + "\texecutable.sh\n"
				+ "120000 blob " + blob + "\tlink\n");
		const auto base = run_fixture_git(
			aRepository,
			{ "commit-tree", rootTree },
			"base\n");
		const auto missingParent = run_fixture_git(
			aRepository,
			{ "commit-tree", rootTree },
			"missing parent\n");
		const auto head = run_fixture_git(
			aRepository,
			{ "commit-tree", rootTree, "-p", missingParent },
			"head\n");
		return {
			.Blob          = blob,
			.NestedTree    = nestedTree,
			.RootTree      = rootTree,
			.MissingParent = missingParent,
			.Base          = object<application::git_commit_id>(base, aAlgorithm),
			.Head          = object<application::git_commit_id>(head, aAlgorithm),
		};
	}

	[[nodiscard]] auto make_rename_chain_fixture(
		const std::filesystem::path&          aRepository,
		const application::git_hash_algorithm aAlgorithm)
		-> rename_chain_fixture
	{
		const auto blob = run_fixture_git(
			aRepository,
			{ "hash-object", "-w", "--stdin" },
			"rename chain\n");
		const auto tree = [&](const std::string_view aPath) {
			return run_fixture_git(
				aRepository,
				{ "mktree" },
				"100644 blob " + blob + "\t" + std::string{ aPath } + "\n");
		};
		const auto base = run_fixture_git(
			aRepository,
			{ "commit-tree", tree("a.cpp") },
			"base\n");
		const auto headOne = run_fixture_git(
			aRepository,
			{ "commit-tree", tree("b.cpp"), "-p", base },
			"head one\n");
		const auto headTwo = run_fixture_git(
			aRepository,
			{ "commit-tree", tree("c.cpp"), "-p", headOne },
			"head two\n");
		return {
			.Base    = object<application::git_commit_id>(base, aAlgorithm),
			.HeadOne = object<application::git_commit_id>(headOne, aAlgorithm),
			.HeadTwo = object<application::git_commit_id>(headTwo, aAlgorithm),
		};
	}

	[[nodiscard]] auto loose_object_path(
		const std::filesystem::path& aRepository,
		const std::string_view       aIdentity) -> std::filesystem::path
	{
		require(aIdentity.size() == 40U || aIdentity.size() == 64U,
				"complete loose-object identity");
		return aRepository / "objects"
			/ std::string{ aIdentity.substr(0U, 2U) }
		/ std::string{ aIdentity.substr(2U) };
	}

	auto initialize_repository(
		application::git_process_port&        aDapter,
		const std::filesystem::path&          aRepository,
		const application::git_hash_algorithm aAlgorithm) -> void
	{
		const auto initialized = aDapter.initialize_bare_repository(
			{ .Repository = aRepository, .Algorithm = aAlgorithm },
			{ });
		require(initialized.has_value(), "initialize app-owned bare repository");
	}

	auto write_spool(
		application::git_process_port&             aDapter,
		const application::git_operation_identity& aOperation,
		const std::span<const std::byte>           aBytes) -> void
	{
		const auto path = aDapter.pack_spool_path(aOperation);
		require(path.has_value(), "derive exact operation spool");
		write_bytes(*path, aBytes);
	}

	auto run_real_git_contract() -> void
	{
		temporary_root root{ "git-real" };
		auto           adapter = make_adapter(
			std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE },
			root.Path);
		require(
			adapter->installation().VersionMajor > 2U
				|| (adapter->installation().VersionMajor == 2U
					&& adapter->installation().VersionMinor >= 39U),
			"bound installation is Git 2.39 or newer");
		const auto repository = repository_path(root.Path, '1');
		initialize_repository(
			*adapter,
			repository,
			application::git_hash_algorithm::sha1);

		const auto operation = make_operation(0x22U);
		const auto spoolPath = adapter->pack_spool_path(operation);
		require(
			spoolPath.has_value()
				&& *spoolPath
					== root.Path / "incoming" / "v1"
						/ (std::string(64U, '2') + ".pack.part"),
			"spool uses exact incoming/v1 operation pack.part grammar");
		write_spool(
			*adapter,
			operation,
			std::as_bytes(std::span{ sha1_pack }));
		const auto pack = object<application::git_pack_id>(
			sha1_pack_hex,
			application::git_hash_algorithm::sha1);
		const auto commit = object<application::git_commit_id>(
			sha1_commit_hex,
			application::git_hash_algorithm::sha1);
		const auto tree = object<application::git_tree_id>(
			sha1_tree_hex,
			application::git_hash_algorithm::sha1);
		const auto indexed = adapter->index_pack(
			{
				.Repository        = repository,
				.Operation         = operation,
				.SpoolBytes        = sha1_pack.size(),
				.MaximumInputBytes = sha1_pack.size(),
				.ExpectedPack      = pack,
			},
			{ });
		require(indexed.has_value() && indexed->Pack == pack, "strict pack import");
		const auto installedPack = repository / "objects" / "pack"
			/ ("pack-" + std::string{ sha1_pack_hex } + ".pack");
		const auto installedIndex = repository / "objects" / "pack"
			/ ("pack-" + std::string{ sha1_pack_hex } + ".idx");
		const auto reverseIndex = repository / "objects" / "pack"
			/ ("pack-" + std::string{ sha1_pack_hex } + ".rev");
		const auto installedBytes = read_text(installedPack);
		require(
			installedBytes.size() == sha1_pack.size()
				&& std::equal(
					installedBytes.begin(),
					installedBytes.end(),
					reinterpret_cast<const char*>(sha1_pack.data())),
			"installed pack is the exact request spool");
		require(
			std::filesystem::is_regular_file(installedIndex)
				&& std::filesystem::file_size(installedIndex) > 0U,
			"matching nonempty pack index exists");
		require(
			!std::filesystem::exists(reverseIndex),
			"strict import creates no reverse index");
		const auto inspected = adapter->inspect_commit(
			{ .Repository = repository, .Commit = commit },
			{ });
		require(
			inspected.has_value() && inspected->Tree == tree,
			"commit and tree objects verified");
		const auto ancestry = adapter->is_ancestor(
			{
				.Repository = repository,
				.Ancestor   = commit,
				.Descendant = commit,
			},
			{ });
		require(
			ancestry == application::git_ancestry::ancestor,
			"fixed ancestry query");

		{
			temporary_root workspaceParent{ "git-agent-workspace" };
			const auto     head = core::git_commit_oid{
				core::git_hash_algorithm::sha1,
				commit.Digest,
			};
			const auto authority    = workspace_authority();
			const auto materialized = adapter->materialize_agent_workspace(
				{
					.Repository      = repository,
					.Materialization = {
						.ApplicationSession = core::application_session_id{ 1U },
						.Authority          = authority,
						.Session            = {
							.Id      = core::agent_session_id{ 1U },
							.Profile = core::external_terminal_profile_id,
							.Binding = {
								.Host        = authority.Host,
								.Repository  = authority.Repository,
								.PullRequest = authority.PullRequest,
								.BaseOid     = head,
								.HeadOid     = head,
								.LeftEpoch   = core::epoch_ordinal{ 1U },
								.RightEpoch  = core::epoch_ordinal{ 1U },
							},
						},
						.ParentDirectory = workspaceParent.Path,
					},
				},
				{ });
			require(materialized.has_value(), "materialize exact agent workspace");
			const auto destination = std::filesystem::path{
				materialized->Workspace.Path
			};
			const auto displaced   = workspaceParent.Path / "displaced-original";
			const auto replacement = workspaceParent.Path / "replacement-substitute";
			std::filesystem::rename(destination, displaced);
			std::filesystem::create_directories(destination / ".git");
			for (const auto& directory : { destination, destination / ".git" }) {
				std::filesystem::permissions(
					directory,
					std::filesystem::perms::owner_all,
					std::filesystem::perm_options::replace);
			}
			write_text(
				destination / ".git" / "bpr-owned-workspace",
				materialized->OwnershipMarker);
			const auto rejected = adapter->cleanup_agent_workspace(*materialized, { });
			require(
				!rejected.has_value()
					&& std::filesystem::is_directory(destination)
					&& std::filesystem::is_directory(displaced),
				"same-path substitute is preserved and original identity is not reauthorized");

			std::filesystem::rename(destination, replacement);
			std::filesystem::rename(displaced, destination);
			const auto cleaned = adapter->cleanup_agent_workspace(*materialized, { });
			require(
				cleaned.has_value() && !std::filesystem::exists(destination)
					&& std::filesystem::is_directory(replacement),
				"restored exact original cleans normally without deleting substitute");
		}

		const auto hookMarker = root.Path / "hook-ran";
		std::filesystem::create_directories(repository / "hooks");
		const auto hook = repository / "hooks" / "reference-transaction";
		write_text(
			hook,
			"#!/bin/sh\n"
			"touch '"
				+ hookMarker.string() + "'\n"
										"exit 91\n");
		std::filesystem::permissions(
			hook,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);

		const application::git_staging_ref stageBase{
			.Operation = operation,
			.Endpoint  = application::git_private_ref_endpoint::base,
		};
		const application::git_staging_ref stageHead{
			.Operation = operation,
			.Endpoint  = application::git_private_ref_endpoint::head,
		};
		const std::array<application::git_ref_mutation, 2U> stage{
			application::git_ref_write{
				.Ref           = stageBase,
				.DesiredObject = commit,
				.ExpectedOld   = application::git_ref_expected_absent{ },
			},
			application::git_ref_write{
				.Ref           = stageHead,
				.DesiredObject = commit,
				.ExpectedOld   = application::git_ref_expected_absent{ },
			},
		};
		require(
			adapter->update_refs(
					   { .Repository = repository, .Mutations = stage },
					   { })
				.has_value(),
			"atomic staging ref transaction");
		require(
			!std::filesystem::exists(hookMarker),
			"repository reference-transaction hook not invoked");
		require(
			std::filesystem::remove(hook),
			"remove hostile repository hook after isolation proof");

		const auto                       scope = make_scope(0x33U);
		const application::git_epoch_ref finalBase{
			.Scope    = scope,
			.Ordinal  = 1U,
			.Endpoint = application::git_private_ref_endpoint::base,
		};
		const application::git_epoch_ref finalHead{
			.Scope    = scope,
			.Ordinal  = 1U,
			.Endpoint = application::git_private_ref_endpoint::head,
		};
		const std::array<application::git_ref_mutation, 4U> publish{
			application::git_ref_write{
				.Ref           = finalBase,
				.DesiredObject = commit,
				.ExpectedOld   = application::git_ref_expected_absent{ },
			},
			application::git_ref_write{
				.Ref           = finalHead,
				.DesiredObject = commit,
				.ExpectedOld   = application::git_ref_expected_absent{ },
			},
			application::git_ref_remove{
				.Ref         = stageBase,
				.ExpectedOld = commit,
			},
			application::git_ref_remove{
				.Ref         = stageHead,
				.ExpectedOld = commit,
			},
		};
		require(
			adapter->update_refs(
					   { .Repository = repository, .Mutations = publish },
					   { })
				.has_value(),
			"four-operation exact publication transaction");
		const auto final = adapter->inspect_ref(
			{ .Repository = repository, .Ref = finalHead },
			{ });
		require(
			final.has_value() && *final == commit,
			"exact final ref inspection");
		const auto staging = adapter->inspect_ref(
			{ .Repository = repository, .Ref = stageHead },
			{ });
		require(
			staging.has_value() && !staging->has_value(),
			"exact staging ref removed");

		const auto                         recoveryOperation = make_operation(0x24U);
		const application::git_staging_ref recoveryRef{
			.Operation = recoveryOperation,
			.Endpoint  = application::git_private_ref_endpoint::base,
		};
		const auto recoveryCommitText = run_fixture_git(
			repository,
			{ "commit-tree", std::string{ sha1_tree_hex } },
			"recovery target\n");
		const auto recoveryCommit = object<application::git_commit_id>(
			recoveryCommitText,
			application::git_hash_algorithm::sha1);
		const std::array<application::git_ref_mutation, 1U> recoveryCreate{
			application::git_ref_write{
				.Ref           = recoveryRef,
				.DesiredObject = recoveryCommit,
				.ExpectedOld   = application::git_ref_expected_absent{ },
			}
		};
		require(
			adapter
				->update_refs(
					{ .Repository = repository, .Mutations = recoveryCreate },
					{ })
				.has_value(),
			"create recovery ref with an exact target");
		const auto recoveryObject = repository / "objects"
			/ recoveryCommitText.substr(0U, 2U)
			/ recoveryCommitText.substr(2U);
		require(
			std::filesystem::remove(recoveryObject),
			"remove recovery ref target object");
		const auto rawRecoveryTarget = adapter->inspect_ref_target(
			{ .Repository = repository, .Ref = recoveryRef },
			{ });
		const auto verifiedRecoveryTarget = adapter->inspect_ref(
			{ .Repository = repository, .Ref = recoveryRef },
			{ });
		require(
			rawRecoveryTarget.has_value()
				&& *rawRecoveryTarget == recoveryCommit
				&& !verifiedRecoveryTarget.has_value()
				&& verifiedRecoveryTarget.error()
					== application::git_process_failure::object_unavailable,
			"recovery reads a wrong physical target separately from missing-object verification");
		const std::array<application::git_ref_mutation, 1U> recoveryRemove{
			application::git_ref_remove{
				.Ref         = recoveryRef,
				.ExpectedOld = recoveryCommit,
			}
		};
		require(
			adapter
				->update_refs(
					{ .Repository = repository, .Mutations = recoveryRemove },
					{ })
				.has_value(),
			"exact expected target removes missing-object recovery ref");
		const auto repeatedIdentityHex = [](const std::string_view aByte) {
			auto result = std::string{ };
			result.reserve(64U);
			for (auto index = 0U; index < 32U; ++index) {
				result += aByte;
			}
			return result;
		};
		const auto recoveryBaseName = "refs/betterpullreview/v1/stage/"
			+ repeatedIdentityHex("24") + "/base";
		const auto finalHeadName = "refs/betterpullreview/v1/scope/"
			+ repeatedIdentityHex("33")
			+ "/epoch/0000000000000001/head";
		static_cast<void>(run_fixture_git(
			repository,
			{ "symbolic-ref", recoveryBaseName, finalHeadName },
			{ },
			false));
		const auto indirectRecoveryTarget = adapter->inspect_ref_target(
			{ .Repository = repository, .Ref = recoveryRef },
			{ });
		require(
			!indirectRecoveryTarget.has_value()
				&& indirectRecoveryTarget.error()
					== application::git_process_failure::malformed_output,
			"recovery target inspection rejects indirect symbolic refs");
		static_cast<void>(run_fixture_git(
			repository,
			{ "symbolic-ref", "--delete", recoveryBaseName },
			{ },
			false));

		auto wrongCommit = commit;
		wrongCommit.Digest.front() ^= 0x01U;
		const std::array<application::git_ref_mutation, 1U> wrongRemove{
			application::git_ref_remove{
				.Ref         = finalHead,
				.ExpectedOld = wrongCommit,
			}
		};
		require(
			adapter
					->update_refs(
						{
							.Repository = repository,
							.Mutations  = wrongRemove,
						},
						{ })
					.error()
				== application::git_process_failure::nonzero_exit,
			"wrong expected-old ref removal fails closed");

		const auto configuredHookMarker = root.Path / "configured-hook-ran";
		const auto configuredHook       = root.Path / "hooks" / "reference-transaction";
		write_executable_canary(
			configuredHook,
			configuredHookMarker,
			"configured-hook");
		const std::array<application::git_ref_mutation, 1U> validRemove{
			application::git_ref_remove{
				.Ref         = finalHead,
				.ExpectedOld = commit,
			}
		};
		require(
			adapter
					->update_refs(
						{
							.Repository = repository,
							.Mutations  = validRemove,
						},
						{ })
					.error()
				== application::git_process_failure::invalid_configuration,
			"nonempty configured hooks directory fails before Git");
		require(
			!std::filesystem::exists(configuredHookMarker),
			"configured hook has zero invocations");
		require(
			std::filesystem::remove(configuredHook),
			"remove configured hook canary");
		const auto stillRetained = adapter->inspect_ref(
			{ .Repository = repository, .Ref = finalHead },
			{ });
		require(
			stillRetained.has_value() && *stillRetained == commit,
			"rejected configured hook cannot mutate refs");

		const auto configuredTemplate = root.Path / "templates" / "hostile-template";
		write_text(configuredTemplate, "must-not-be-consumed");
		const auto blockedRepository = repository_path(root.Path, '6');
		require(
			adapter
					->initialize_bare_repository(
						{
							.Repository = blockedRepository,
							.Algorithm  = application::git_hash_algorithm::sha1,
						},
						{ })
					.error()
				== application::git_process_failure::invalid_configuration,
			"nonempty configured templates directory fails before Git");
		require(
			!std::filesystem::exists(blockedRepository),
			"rejected template creates no repository");
		require(
			std::filesystem::remove(configuredTemplate),
			"remove configured template canary");

		write_text(
			repository / "config",
			read_text(repository / "config")
				+ "[include]\n\tpath = /tmp/bpr-hostile-config\n");
		require(
			adapter
					->inspect_commit(
						{ .Repository = repository, .Commit = commit },
						{ })
					.error()
				== application::git_process_failure::invalid_repository,
			"hostile repository config rejected before Git");
		adapter.reset();
	}

	auto run_commit_inspection_batch_contract() -> void
	{
		temporary_root root{ "git-commit-inspection" };
		auto           adapter    = make_adapter(make_fake_git_executable(root.Path), root.Path);
		const auto     repository = repository_path(root.Path, '3');
		initialize_repository(*adapter, repository, application::git_hash_algorithm::sha1);
		const auto commit  = object<application::git_commit_id>(sha1_commit_hex, application::git_hash_algorithm::sha1);
		const auto inspect = [&] { return adapter->inspect_commit({ .Repository = repository, .Commit = commit }, { }); };
		const auto log     = root.Path / "invocations.log";
		write_text(log, "");
		const auto result   = inspect();
		const auto launches = read_text(log);
		require(result && !result->HasFirstParent && result->Tree == object<application::git_tree_id>(sha1_tree_hex, application::git_hash_algorithm::sha1)
					&& launches.starts_with("BEGIN\n") && launches.find("BEGIN\n", 1U) == std::string::npos
					&& launches.find("arg=--batch-check=%(objectname) %(objecttype)\n") != std::string::npos,
				"one batch process verifies the exact commit and present root tree");
		const auto prefix = std::string{ sha1_commit_hex } + " commit\n" + std::string{ sha1_commit_hex } + "^1 missing\n";
		for (const auto& output : { prefix, prefix + std::string{ sha1_tree_hex } + " blob\n",
									prefix + "invalid tree\n", prefix + std::string{ sha1_tree_hex } + " tree",
									prefix + std::string{ sha1_tree_hex } + " tree\nextra\n" }) {
			write_text(root.Path / "commit-inspection-output", output);
			const auto invalid = inspect();
			require(!invalid && invalid.error() == application::git_process_failure::malformed_output,
					"a truncated, extra, malformed or wrongly typed tree record is refused");
		}
	}

	auto run_comparison_parser_contract() -> void
	{
		temporary_root root{ "git-comparison-parser" };
		auto           adapter    = make_adapter(make_fake_git_executable(root.Path), root.Path);
		const auto     repository = repository_path(root.Path, '3');
		initialize_repository(*adapter, repository, application::git_hash_algorithm::sha1);
		const auto commit = object<application::git_commit_id>(sha1_commit_hex, application::git_hash_algorithm::sha1);
		for (const auto& output : std::vector<std::string>{ "", "invalid\n", std::string{ sha1_commit_hex },
															std::string{ sha1_commit_hex } + "\n\n", std::string{ sha1_commit_hex } + "\n" + std::string{ sha1_commit_hex } + "\n" }) {
			write_text(root.Path / "comparison-output", output);
			const auto result = adapter->derive_comparison_base(
				{ .Repository = repository, .Head = commit, .SelectedBase = commit }, { });
			require(!result && result.error() == application::git_process_failure::malformed_output,
					"empty, truncated, invalid or duplicate merge-base output cannot claim a candidate");
		}
		write_text(root.Path / "comparison-output", std::string(2048U, 'f'));
		const auto large = adapter->derive_comparison_base(
			{ .Repository = repository, .Head = commit, .SelectedBase = commit }, { });
		require(!large && large.error() == application::git_process_failure::standard_output_limit,
				"merge-base output remains bounded before parsing");
		for (const auto& output : std::vector<std::string>{ "", "1", "1\n2\n", "1x\n", "9223372036854775808\n" }) {
			write_text(root.Path / "committer-output", output);
			const auto result = adapter->read_committer_time_seconds({ .Repository = repository, .Commit = commit }, { });
			require(!result && result.error() == application::git_process_failure::malformed_output,
					"missing, multi-line or overflowing committer dates are unavailable errors");
		}
		write_text(root.Path / "committer-output", std::string(64U, '1'));
		const auto largeTime = adapter->read_committer_time_seconds({ .Repository = repository, .Commit = commit }, { });
		require(!largeTime && largeTime.error() == application::git_process_failure::standard_output_limit,
				"committer timestamp output has a dedicated small bound");
	}

	auto run_comparison_base_contract() -> void
	{
		temporary_root root{ "git-comparison-base" };
		auto           adapter  = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, root.Path);
		const auto     exercise = [&](const application::git_hash_algorithm aAlgorithm, const char aDigit) {
			using status          = application::git_comparison_base_status;
			const auto repository = repository_path(root.Path, aDigit);
			initialize_repository(*adapter, repository, aAlgorithm);
			const auto tree   = run_fixture_git(repository, { "mktree" });
			const auto commit = [&](const std::string& aMessage, const std::vector<std::string>& aParents) {
				auto arguments = std::vector<std::string>{ "commit-tree", tree };
				for (const auto& parent : aParents) {
					arguments.insert(arguments.end(), { "-p", parent });
				}
				return run_fixture_git(repository, arguments, aMessage + "\n");
			};
			const auto initial       = commit("initial", { });
			const auto shared        = commit("shared", { initial });
			const auto observedBase  = commit("observed base", { shared });
			const auto oldHead       = commit("retained old head", { observedBase });
			const auto rewrittenBase = commit("rewritten base", { shared });
			const auto unrelated     = commit("unrelated root", { });
			const auto crossOne      = commit("criss cross one", { observedBase, rewrittenBase });
			const auto crossTwo      = commit("criss cross two", { rewrittenBase, observedBase });
			const auto query         = [&](const std::string& aHead, const std::string& aBase) {
				return adapter->derive_comparison_base({
														   .Repository   = repository,
														   .Head         = object<application::git_commit_id>(aHead, aAlgorithm),
														   .SelectedBase = object<application::git_commit_id>(aBase, aAlgorithm),
													   },
													   { });
			};
			const auto original  = query(oldHead, observedBase);
			const auto rewritten = query(oldHead, rewrittenBase);
			require(original && original->Status == status::unique
						&& original->Base == object<application::git_commit_id>(observedBase, aAlgorithm)
						&& rewritten && rewritten->Status == status::unique
						&& rewritten->Base == object<application::git_commit_id>(shared, aAlgorithm),
					"rewritten base changes derived comparison without altering the exact observed base");
			const auto disconnected = query(oldHead, unrelated);
			require(disconnected && disconnected->Status == status::no_common_ancestor && !disconnected->Base,
					"unrelated rewritten base has no comparison candidate");
			const auto cross = query(crossOne, crossTwo);
			require(cross && cross->Status == status::multiple_merge_bases && !cross->Base,
					"criss-cross ancestry never selects one of multiple best merge bases");
			const auto missingText = std::string(aAlgorithm == application::git_hash_algorithm::sha1 ? 40U : 64U, 'f');
			const auto missing     = query(missingText, observedBase);
			const auto missingBase = query(oldHead, missingText);
			require(missing && missing->Status == status::objects_unavailable && !missing->Base
						&& missingBase && missingBase->Status == status::objects_unavailable && !missingBase->Base,
					"missing exact head or selected base has explicit unavailable ancestry");
			const auto dated = run_fixture_git(repository, { "hash-object", "-t", "commit", "-w", "--stdin" },
											   "tree " + tree + "\nauthor Fixture <fixture@example.invalid> 946684800 +0000\n"
																"committer Fixture <fixture@example.invalid> 946688400 +0130\n\ndifferent committer UTC time\n");
			const auto time  = adapter->read_committer_time_seconds(
				{ .Repository = repository, .Commit = object<application::git_commit_id>(dated, aAlgorithm) }, { });
			require(time && *time == 946688400,
					"committer UTC seconds are distinct from author time and do not apply the local offset twice");
			// [[BPR-1340]]. A sparse acquisition stores a wanted head with its
			// tree but without its parent. Its committer time is in the commit
			// itself, so the missing ancestor must not make it unavailable.
			const auto sparse     = run_fixture_git(repository, { "hash-object", "-t", "commit", "-w", "--stdin" },
													"tree " + tree + "\nparent " + missingText + "\nauthor Fixture <fixture@example.invalid> 946684800 +0000\n"
																								 "committer Fixture <fixture@example.invalid> 946692000 +0000\n\nsparse head without its parent\n");
			const auto sparseTime = adapter->read_committer_time_seconds(
				{ .Repository = repository, .Commit = object<application::git_commit_id>(sparse, aAlgorithm) }, { });
			require(sparseTime && *sparseTime == 946692000,
					"a head stored without its parent still has its committer date");
			const auto missingTime = adapter->read_committer_time_seconds(
				{ .Repository = repository, .Commit = object<application::git_commit_id>(missingText, aAlgorithm) }, { });
			require(missingTime && !*missingTime, "missing commit leaves committer date unavailable");
			auto stop = std::stop_source{ };
			stop.request_stop();
			const auto stopped     = adapter->derive_comparison_base({ .Repository   = repository,
																	   .Head         = object<application::git_commit_id>(oldHead, aAlgorithm),
																	   .SelectedBase = object<application::git_commit_id>(observedBase, aAlgorithm) },
																	 stop.get_token());
			const auto stoppedTime = adapter->read_committer_time_seconds(
				{ .Repository = repository, .Commit = object<application::git_commit_id>(dated, aAlgorithm) }, stop.get_token());
			require(!stopped && stopped.error() == application::git_process_failure::cancelled
						&& !stoppedTime && stoppedTime.error() == application::git_process_failure::cancelled,
					"comparison and committer-time queries honor cancellation");
			write_text(repository / "shallow", observedBase + "\n");
			const auto shallow = query(oldHead, observedBase);
			require(!shallow && shallow.error() == application::git_process_failure::invalid_repository,
					"shallow boundaries cannot masquerade as complete comparison history");
			require(std::filesystem::remove(repository / "shallow"), "remove exact shallow fixture marker");
			const auto initialObject = repository / "objects" / initial.substr(0U, 2U) / initial.substr(2U);
			require(std::filesystem::remove(initialObject), "remove one exact fixture ancestor");
			const auto incomplete = query(oldHead, oldHead);
			require(incomplete && incomplete->Status == status::objects_unavailable && !incomplete->Base,
					"even identical endpoints cannot conceal missing reachable parents");
		};
		exercise(application::git_hash_algorithm::sha1, '1');
		exercise(application::git_hash_algorithm::sha256, '2');
	}

	/// [[BPR-2328]]. A local merge check names the conflicting files of a
	/// clean merge, a content conflict, a rename/delete conflict and a binary
	/// conflict, refuses a repository without both sides' history and a
	/// cancelled check, and leaves the repository byte-identical: its merge
	/// objects go to a private directory that is gone afterwards.
	auto run_merge_check_contract() -> void
	{
		temporary_root root{ "git-merge-check" };
		auto           adapter  = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, root.Path);
		const auto     checks   = std::filesystem::canonical(root.Path) / "merge-checks";
		const auto     exercise = [&](const application::git_hash_algorithm aAlgorithm, const char aDigit) {
			const auto repository = repository_path(root.Path, aDigit);
			initialize_repository(*adapter, repository, aAlgorithm);
			const auto blob = [&](const std::string_view aBytes) { return run_fixture_git(repository, { "hash-object", "-w", "--stdin" }, aBytes); };
			const auto tree = [&](const std::vector<std::pair<std::string, std::string>>& aFiles) {
				auto listing = std::string{ };
				for (const auto& [name, object] : aFiles) {
					listing += "100644 blob " + object + "\t" + name + "\n";
				}
				return run_fixture_git(repository, { "mktree" }, listing);
			};
			const auto commit = [&](const std::string& aTree, const std::optional<std::string>& aParent, const std::string& aMessage) {
				auto arguments = std::vector<std::string>{ "commit-tree", aTree };
				if (aParent) {
					arguments.insert(arguments.end(), { "-p", *aParent });
				}
				return run_fixture_git(repository, arguments, aMessage + "\n");
			};
			const auto text      = blob("a\nb\nc\n");
			const auto kept      = blob("keep this file\nas it is\n");
			const auto binary    = blob(std::string_view{ "\0\1binary\0", 10U });
			const auto untouched = blob("x\n");
			const auto origin    = commit(tree({ { "b.bin", binary }, { "clean.txt", untouched }, { "f.txt", text }, { "r.txt", kept } }), std::nullopt, "root");
			// The base tip: edits f.txt, deletes r.txt, edits b.bin and clean.txt.
			const auto baseTip = commit(tree({ { "b.bin", blob(std::string_view{ "\0\3binary\0", 10U }) }, { "clean.txt", blob("y\n") }, { "f.txt", blob("a\nBASE\nc\n") } }), origin, "base tip");
			// Four heads from the root, one per outcome.
			const auto cleanHead   = commit(tree({ { "b.bin", binary }, { "clean.txt", untouched }, { "f.txt", text }, { "new.txt", blob("new\n") }, { "r.txt", kept } }), origin, "adds a file");
			const auto contentHead = commit(tree({ { "b.bin", binary }, { "clean.txt", untouched }, { "f.txt", blob("a\nHEAD\nc\n") }, { "r.txt", kept } }), origin, "edits the same line");
			const auto renameHead  = commit(tree({ { "b.bin", binary }, { "clean.txt", untouched }, { "f.txt", text }, { "r2.txt", kept } }), origin, "renames the deleted file");
			const auto binaryHead  = commit(tree({ { "b.bin", blob(std::string_view{ "\0\2binary\0", 10U }) }, { "clean.txt", untouched }, { "f.txt", text }, { "r.txt", kept } }), origin, "edits the binary file");
			const auto id          = [aAlgorithm](const std::string& aHex) { return object<application::git_commit_id>(aHex, aAlgorithm); };
			const auto check       = [&](const std::string& aHead, const std::stop_token aStop = { }) {
				return adapter->check_merge({ .Repository = repository, .Base = id(baseTip), .Head = id(aHead) }, aStop);
			};
			const auto files = [&repository] {
				auto held = std::map<std::string, std::string>{ };
				for (const auto& entry : std::filesystem::recursive_directory_iterator{ repository }) {
					held.emplace(entry.path().generic_string(), entry.is_regular_file() ? read_text(entry.path()) : std::string{ "<directory>" });
				}
				return held;
			};
			const auto before = files();

			const auto clean = check(cleanHead);
			require(clean && !clean->Conflicted && clean->Paths.empty(), "a clean merge names no file");
			const auto content = check(contentHead);
			require(content && content->Conflicted && content->Paths == std::vector<std::string>{ "f.txt" }, "a content conflict names its file");
			const auto renamed = check(renameHead);
			require(renamed && renamed->Conflicted && renamed->Paths == std::vector<std::string>{ "r2.txt" },
					"a rename on one side and a delete on the other names the renamed file");
			const auto binaryConflict = check(binaryHead);
			require(binaryConflict && binaryConflict->Conflicted && binaryConflict->Paths == std::vector<std::string>{ "b.bin" }, "a binary conflict names its file");
			require(files() == before, "the repository is byte-identical after four merges, three of them conflicting");

			// A sparse cache: the head's commit and tree without its parent.
			const auto missingParent = std::string(aAlgorithm == application::git_hash_algorithm::sha1 ? 40U : 64U, 'e');
			const auto sparseHead    = run_fixture_git(repository, { "hash-object", "-t", "commit", "-w", "--stdin" },
													   "tree " + run_fixture_git(repository, { "rev-parse", contentHead + "^{tree}" }) + "\nparent " + missingParent
														   + "\nauthor Fixture <fixture@example.invalid> 946684800 +0000\ncommitter Fixture <fixture@example.invalid> 946684800 +0000\n\nsparse head\n");
			const auto sparseBefore  = files();
			const auto sparse        = check(sparseHead);
			require(!sparse && sparse.error() == application::git_process_failure::object_unavailable,
					"a head without its history is unavailable, not merged");
			auto stop = std::stop_source{ };
			stop.request_stop();
			const auto cancelled = check(contentHead, stop.get_token());
			require(!cancelled && cancelled.error() == application::git_process_failure::cancelled, "a cancelled check answers cancelled");
			const auto other = aAlgorithm == application::git_hash_algorithm::sha1 ? application::git_hash_algorithm::sha256 : application::git_hash_algorithm::sha1;
			const auto mixed = adapter->check_merge(
				{ .Repository = repository, .Base = id(baseTip), .Head = object<application::git_commit_id>(std::string(other == application::git_hash_algorithm::sha1 ? 40U : 64U, 'a'), other) }, { });
			require(!mixed && mixed.error() == application::git_process_failure::invalid_request, "two object formats are refused");
			require(files() == sparseBefore, "refused and cancelled checks leave the repository byte-identical too");
			auto residue = std::error_code{ };
			require(std::filesystem::is_directory(checks) && std::filesystem::is_empty(checks, residue) && !residue,
					"no private object directory is left behind");
		};
		exercise(application::git_hash_algorithm::sha1, '1');
		exercise(application::git_hash_algorithm::sha256, '2');
	}

	[[nodiscard]] auto raw_change(std::string_view aModes, std::string_view aLeft, std::string_view aRight, std::string_view aStatus, std::initializer_list<std::string_view> aPaths) -> std::string
	{
		auto raw = std::string{ ":" };
		raw.append(aModes).append(" ").append(aLeft).append(" ").append(aRight).append(" ").append(aStatus).push_back('\0');
		for (const auto path : aPaths) {
			raw.append(path).push_back('\0');
		}
		return raw;
	}
	auto run_changed_catalogue_parser_contract() -> void
	{
		const auto blob   = std::string(40U, 'a');
		const auto raw    = raw_change("100644 100644", blob, blob, "R100", { "old/path", "new/path" });
		const auto parsed = git_adapter::detail::parse_changed_entries(raw, application::git_hash_algorithm::sha1);
		require(parsed && parsed->size() == 1U && parsed->at(0U).Left->Path == "old/path" && parsed->at(0U).Right->Path == "new/path", "raw exact rename parser preserves both paths");
		for (const auto& bad : { raw.substr(0U, raw.size() - 1U), raw_change("100644 100644", blob, std::string(40U, 'b'), "R100", { "old", "new" }), raw_change("000000 100644", blob, blob, "A", { "path" }), raw_change("100644 100644", blob, blob, "M", { "../escape" }) }) {
			require(!git_adapter::detail::parse_changed_entries(bad, application::git_hash_algorithm::sha1), "malformed/truncated/unproven/escaping raw catalogue is refused atomically");
		}
		require(!git_adapter::detail::parse_changed_entries(std::string(application::maximum_git_changed_catalogue_bytes + 1U, 'x'), application::git_hash_algorithm::sha1), "raw catalogue output bound refuses before membership");
	}

	auto run_connectivity_contract() -> void
	{
		temporary_root root{ "git-connectivity" };
		auto           adapter = make_adapter(
			std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE },
			root.Path);
		const auto exercise =
			[&](const application::git_hash_algorithm aAlgorithm,
				const char                            aRepositoryDigit,
				const std::string_view                aLabel)
			-> connectivity_fixture {
			const auto repository = repository_path(root.Path, aRepositoryDigit);
			initialize_repository(*adapter, repository, aAlgorithm);
			const auto fixture = make_connectivity_fixture(repository, aAlgorithm);
			const auto expect =
				[&](const bool aCondition, const std::string_view aClaim) {
					require(
						aCondition,
						std::string{ aLabel } + ": " + std::string{ aClaim });
				};
			const auto fixtureBlob = object<application::git_blob_id>(
				fixture.Blob, aAlgorithm);
			const auto nestedBlob = adapter->find_blob_at_path(
				{
					.Repository = repository,
					.Commit     = fixture.Base,
					.Path       = "directory/file.txt",
				},
				{ });
			expect(
				nestedBlob.has_value() && *nestedBlob == std::optional{ fixtureBlob },
				"exact nested path resolves its blob identity");
			const auto executableBlob = adapter->find_blob_at_path(
				{
					.Repository = repository,
					.Commit     = fixture.Base,
					.Path       = "executable.sh",
				},
				{ });
			const auto symlinkBlob = adapter->find_blob_at_path(
				{
					.Repository = repository,
					.Commit     = fixture.Base,
					.Path       = "link",
				},
				{ });
			expect(
				executableBlob.has_value()
					&& *executableBlob == std::optional{ fixtureBlob }
					&& symlinkBlob.has_value()
					&& *symlinkBlob == std::optional{ fixtureBlob },
				"regular executable and symlink modes retain blob semantics");
			const auto absentBlob = adapter->find_blob_at_path(
				{
					.Repository = repository,
					.Commit     = fixture.Base,
					.Path       = "absent.txt",
				},
				{ });
			expect(
				absentBlob.has_value() && !absentBlob->has_value(),
				"absent exact path remains a typed empty result");
			const auto treeEntry = adapter->find_blob_at_path(
				{
					.Repository = repository,
					.Commit     = fixture.Base,
					.Path       = "directory",
				},
				{ });
			expect(
				!treeEntry.has_value()
					&& treeEntry.error()
						== application::git_process_failure::malformed_output,
				"tree entry is refused instead of being mistaken for a blob");
			const auto parentPath = adapter->find_blob_at_path(
				{
					.Repository = repository,
					.Commit     = fixture.Base,
					.Path       = "../file.txt",
				},
				{ });
			expect(
				!parentPath.has_value()
					&& parentPath.error()
						== application::git_process_failure::invalid_request,
				"non-normal repository path is refused before Git");
			auto cancelledSource = std::stop_source{ };
			static_cast<void>(cancelledSource.request_stop());
			const auto cancelled = adapter->find_blob_at_path(
				{
					.Repository = repository,
					.Commit     = fixture.Base,
					.Path       = "directory/file.txt",
				},
				cancelledSource.get_token());
			expect(
				!cancelled.has_value()
					&& cancelled.error()
						== application::git_process_failure::cancelled,
				"pre-cancelled lookup never reaches Git");

			const auto chain     = make_rename_chain_fixture(repository, aAlgorithm);
			auto       catalogue = recording_changed_entry_sink{ };
			const auto changed   = adapter->changed_entries({ repository, chain.HeadOne, chain.HeadTwo }, catalogue, { });
			expect(changed.has_value() && catalogue.Entries.size() == 1U && catalogue.Entries[0].Change == 'R'
					   && catalogue.Entries[0].Left && catalogue.Entries[0].Right && catalogue.Entries[0].Left->Path == "b.cpp" && catalogue.Entries[0].Right->Path == "c.cpp"
					   && catalogue.Entries[0].Left->Object == catalogue.Entries[0].Right->Object,
				   "installed Git exact pair emits complete pure-rename catalogue with both exact paths and blob proof");
			catalogue.Entries.clear();
			const auto historical = adapter->changed_entries({ repository, chain.Base, chain.HeadOne }, catalogue, { });
			expect(historical.has_value() && catalogue.Entries.size() == 1U && catalogue.Entries[0].Left->Path == "a.cpp" && catalogue.Entries[0].Right->Path == "b.cpp", "historical exact-tree catalogue differs from today's c.cpp path");
			catalogue.Entries.clear();
			const auto absent = adapter->changed_entries({ repository, object<application::git_commit_id>(std::string(aAlgorithm == application::git_hash_algorithm::sha1 ? 40U : 64U, 'f'), aAlgorithm), chain.HeadTwo }, catalogue, { });
			expect(!absent && catalogue.Entries.empty(), "missing exact historical commit cannot report an empty successful catalogue");
			const auto copySource      = run_fixture_git(repository, { "hash-object", "-w", "--stdin" }, "rename chain\n");
			const auto modifiedSource  = run_fixture_git(repository, { "hash-object", "-w", "--stdin" }, "modified source\n");
			auto       copiedTreeInput = std::string{ "100644 blob " };
			copiedTreeInput.append(modifiedSource).append("\ta.cpp\n100644 blob ").append(copySource).append("\tcopy.cpp\n");
			const auto copiedTree   = run_fixture_git(repository, { "mktree" }, copiedTreeInput);
			const auto copiedCommit = run_fixture_git(repository, { "commit-tree", copiedTree }, "copied\n");
			catalogue.Entries.clear();
			const auto copied = adapter->changed_entries({ repository, chain.Base, object<application::git_commit_id>(copiedCommit, aAlgorithm) }, catalogue, { });
			expect(copied && catalogue.Entries.size() == 2U && std::ranges::any_of(catalogue.Entries, [](const auto& aEntry) { return aEntry.Change == 'C' && aEntry.Left && aEntry.Right && aEntry.Left->Path == "a.cpp" && aEntry.Right->Path == "copy.cpp" && aEntry.Left->Object == aEntry.Right->Object; }), "installed Git copies retain their evidenced source path and exact blob on both sides");
			const auto forward = adapter->find_rename_pairs(
				{
					.Repository   = repository,
					.Left         = chain.HeadOne,
					.Right        = chain.HeadTwo,
					.CurrentPath  = "c.cpp",
					.PreviousPath = "a.cpp",
				},
				{ });
			expect(
				forward.has_value() && forward->Count == 1U
					&& forward->Records[0U]
						== application::git_rename_pair{
							.LeftPath  = "b.cpp",
							.RightPath = "c.cpp",
						},
				"three-commit a-to-b-to-c chain resolves the selected H1-to-H2 rename");
			const auto reverse = adapter->find_rename_pairs(
				{
					.Repository   = repository,
					.Left         = chain.HeadTwo,
					.Right        = chain.HeadOne,
					.CurrentPath  = "c.cpp",
					.PreviousPath = "a.cpp",
				},
				{ });
			expect(
				reverse.has_value() && reverse->Count == 1U
					&& reverse->Records[0U]
						== application::git_rename_pair{
							.LeftPath  = "c.cpp",
							.RightPath = "b.cpp",
						},
				"the same selected rename reverses with the selected commit order");
			const auto unchangedBefore = adapter->find_rename_pairs(
				{
					.Repository   = repository,
					.Left         = chain.Base,
					.Right        = chain.Base,
					.CurrentPath  = "c.cpp",
					.PreviousPath = "a.cpp",
				},
				{ });
			const auto unchangedAfter = adapter->find_rename_pairs(
				{
					.Repository   = repository,
					.Left         = chain.HeadTwo,
					.Right        = chain.HeadTwo,
					.CurrentPath  = "c.cpp",
					.PreviousPath = "a.cpp",
				},
				{ });
			expect(
				unchangedBefore.has_value() && unchangedBefore->Count == 0U
					&& unchangedAfter.has_value() && unchangedAfter->Count == 0U,
				"unchanged selected endpoints produce no invented rename record");
			const auto emptyBlob = object<application::git_blob_id>(
				run_fixture_git(
					repository,
					{ "hash-object", "-w", "--stdin" },
					{ }),
				aAlgorithm);
			auto       emptySink         = recording_blob_sink{ };
			const auto emptyMaterialized = adapter->materialize_blob(
				{
					.Repository   = repository,
					.Blob         = emptyBlob,
					.MaximumBytes = 1U,
				},
				emptySink,
				{ });
			expect(
				emptyMaterialized.has_value()
					&& emptySink.Blob == emptyBlob
					&& emptySink.Bytes.empty(),
				"empty blob materialization returns an exact empty byte vector");
			auto       materializedSink = recording_blob_sink{ };
			const auto materialized     = adapter->materialize_blob(
				{
					.Repository   = repository,
					.Blob         = fixtureBlob,
					.MaximumBytes = application::maximum_git_blob_materialization_bytes,
				},
				materializedSink,
				{ });
			const auto fixtureBytes = std::string_view{ "connected fixture blob\n" };
			expect(
				materialized.has_value() && materializedSink.Blob == fixtureBlob
					&& std::ranges::equal(materializedSink.Bytes, fixtureBytes),
				"exact blob materialization returns byte-for-byte content");
			auto       limitedSink = recording_blob_sink{ };
			const auto limited     = adapter->materialize_blob(
				{
					.Repository   = repository,
					.Blob         = fixtureBlob,
					.MaximumBytes = fixtureBytes.size() - 1U,
				},
				limitedSink,
				{ });
			expect(
				!limited.has_value()
					&& limited.error()
						== application::git_process_failure::standard_output_limit
					&& !limitedSink.Blob.has_value(),
				"declared oversize blob is rejected before content retention");
			auto       wrongTypeSink = recording_blob_sink{ };
			const auto wrongType     = adapter->materialize_blob(
				{
					.Repository = repository,
					.Blob       = application::git_blob_id{
						.Algorithm = fixture.Base.Algorithm,
						.Digest    = fixture.Base.Digest,
					},
					.MaximumBytes = 1024U,
				},
				wrongTypeSink, { });
			expect(
				!wrongType.has_value()
					&& wrongType.error()
						== application::git_process_failure::malformed_output
					&& !wrongTypeSink.Blob.has_value(),
				"non-blob object identity fails typed materialization closed");
			const auto verify =
				[&] {
					return adapter->verify_connectivity(
						{
							.Repository = repository,
							.Base       = fixture.Base,
							.Head       = fixture.Head,
						},
						{ });
				};
			expect(
				verify().has_value(),
				"base/head graph is completely connected");

			const auto missingIdentity = std::string(
				aAlgorithm == application::git_hash_algorithm::sha1
					? 40U
					: 64U,
				'f');
			const auto unavailableAncestor = adapter->is_ancestor(
				{
					.Repository = repository,
					.Ancestor   = object<application::git_commit_id>(
						missingIdentity,
						aAlgorithm),
					.Descendant = fixture.Head,
				},
				{ });
			expect(
				!unavailableAncestor.has_value()
					&& unavailableAncestor.error()
						== application::git_process_failure::
							object_unavailable,
				"missing exact ancestor is distinguished from other process failures");

			expect(
				std::filesystem::remove(
					loose_object_path(
						repository,
						fixture.MissingParent)),
				"remove exact parent object fixture");
			const auto missingParent = verify();
			expect(
				!missingParent.has_value()
					&& missingParent.error()
						== application::git_process_failure::nonzero_exit,
				"missing head parent fails complete connectivity");
			// fsck reports the closure on standard output; the detail counts
			// it without naming the object (BPR-0852).
			expect(
				!missingParent.has_value()
					&& missingParent.error().Detail.find("1 missing commit") != std::string::npos
					&& missingParent.error().Detail.find(fixture.MissingParent) == std::string::npos,
				"a connectivity refusal names the missing object's kind, not its name");
			expect(
				run_fixture_git(
					repository,
					{ "commit-tree", fixture.RootTree },
					"missing parent\n")
					== fixture.MissingParent,
				"restore exact parent object fixture");
			expect(
				verify().has_value(),
				"restored parent restores complete connectivity");

			expect(
				std::filesystem::remove(
					loose_object_path(
						repository,
						fixture.NestedTree)),
				"remove exact nested-tree object fixture");
			const auto missingTree = verify();
			expect(
				!missingTree.has_value()
					&& missingTree.error()
						== application::git_process_failure::nonzero_exit,
				"missing nested tree fails complete connectivity");
			expect(
				run_fixture_git(
					repository,
					{ "mktree" },
					"100644 blob " + fixture.Blob + "\tfile.txt\n")
					== fixture.NestedTree,
				"restore exact nested-tree object fixture");
			expect(
				verify().has_value(),
				"restored nested tree restores complete connectivity");

			expect(
				std::filesystem::remove(
					loose_object_path(repository, fixture.Blob)),
				"remove exact blob object fixture");
			const auto missingBlob = verify();
			expect(
				!missingBlob.has_value()
					&& missingBlob.error()
						== application::git_process_failure::nonzero_exit,
				"missing nested blob fails complete connectivity");
			expect(
				run_fixture_git(
					repository,
					{ "hash-object", "-w", "--stdin" },
					"connected fixture blob\n")
					== fixture.Blob,
				"restore exact blob object fixture");
			expect(
				verify().has_value(),
				"restored blob restores complete connectivity");

			expect(
				std::filesystem::remove(
					loose_object_path(repository, fixture.RootTree)),
				"remove exact commit tree fixture");
			const auto corruptCommit = adapter->inspect_commit(
				{
					.Repository = repository,
					.Commit     = fixture.Head,
				},
				{ });
			expect(
				!corruptCommit.has_value()
					&& corruptCommit.error()
						== application::git_process_failure::nonzero_exit,
				"missing tree is not weakened into object-unavailable ancestry");
			expect(
				run_fixture_git(
					repository,
					{ "mktree" },
					"040000 tree " + fixture.NestedTree
						+ "\tdirectory\n"
						+ "100755 blob " + fixture.Blob
						+ "\texecutable.sh\n"
						+ "120000 blob " + fixture.Blob + "\tlink\n")
					== fixture.RootTree,
				"restore exact commit tree fixture");
			expect(
				verify().has_value(),
				"restored commit tree restores complete connectivity");
			return fixture;
		};

		static_cast<void>(
			exercise(
				application::git_hash_algorithm::sha1,
				'7',
				"SHA-1"));
		const auto sha256 = exercise(
			application::git_hash_algorithm::sha256,
			'8',
			"SHA-256");

		auto mismatchedHead      = sha256.Head;
		mismatchedHead.Algorithm = application::git_hash_algorithm::sha1;
		const auto mismatched    = adapter->verify_connectivity(
			{
				.Repository = repository_path(root.Path, '8'),
				.Base       = sha256.Base,
				.Head       = mismatchedHead,
			},
			{ });
		require(
			!mismatched.has_value()
				&& mismatched.error()
					== application::git_process_failure::invalid_request,
			"mixed-algorithm connectivity request fails before Git");
	}

	auto run_rename_parser_contract() -> void
	{
		temporary_root root{ "git-rename-parser" };
		const auto     fakeGitPath = make_fake_git_executable(root.Path);
		auto           adapter     = make_adapter(fakeGitPath, root.Path);
		const auto     repository  = repository_path(root.Path, '7');
		initialize_repository(
			*adapter,
			repository,
			application::git_hash_algorithm::sha1);
		const auto commit = object<application::git_commit_id>(
			sha1_commit_hex,
			application::git_hash_algorithm::sha1);
		const auto request = application::git_rename_pair_request{
			.Repository   = repository,
			.Left         = commit,
			.Right        = commit,
			.CurrentPath  = "c.cpp",
			.PreviousPath = "a.cpp",
		};
		const auto record = [](const std::string_view aStatus,
							   const std::string_view aLeft,
							   const std::string_view aRight) {
			auto result = std::string{ aStatus };
			result.push_back('\0');
			result.append(aLeft);
			result.push_back('\0');
			result.append(aRight);
			result.push_back('\0');
			return result;
		};
		const auto output = root.Path / "rename-output";

		write_text(output, record("R100", "b.cpp", "c.cpp"));
		const auto parsed = adapter->find_rename_pairs(request, { });
		require(
			parsed.has_value() && parsed->Count == 1U
				&& parsed->Records[0U]
					== application::git_rename_pair{
						.LeftPath  = "b.cpp",
						.RightPath = "c.cpp",
					},
			"strict rename parser preserves one causally bound NUL record");

		write_text(
			output,
			record("R100", "b.cpp", "c.cpp")
				+ record("R075", "a.cpp", "d.cpp"));
		const auto multiple = adapter->find_rename_pairs(request, { });
		require(
			multiple.has_value() && multiple->Count == 2U,
			"strict parser retains bounded multiple records for host ambiguity refusal");

		auto malformed = record("R100", "b.cpp", "c.cpp");
		malformed.pop_back();
		write_text(output, malformed);
		require(
			adapter->find_rename_pairs(request, { }).error()
				== application::git_process_failure::malformed_output,
			"rename parser rejects a truncated NUL record");
		write_text(output, record("R049", "a.cpp", "b.cpp"));
		require(
			adapter->find_rename_pairs(request, { }).error()
				== application::git_process_failure::malformed_output,
			"rename parser rejects a score outside the fixed threshold");
		write_text(output, record("R100", "x.cpp", "y.cpp"));
		const auto unbound = adapter->find_rename_pairs(request, { });
		require(
			unbound.has_value() && unbound->Count == 0U,
			"rename parser filters a record unbound to accepted row candidates");

		auto unrelated = std::string{ };
		for (auto index = std::size_t{ 0U };
			 index <= application::maximum_git_rename_pair_records;
			 ++index) {
			unrelated += record(
				"R100",
				"unrelated-left-" + std::to_string(index) + ".cpp",
				"unrelated-right-" + std::to_string(index) + ".cpp");
		}
		write_text(output, unrelated + record("R100", "b.cpp", "c.cpp"));
		const auto filtered = adapter->find_rename_pairs(request, { });
		require(
			filtered.has_value() && filtered->Count == 1U
				&& filtered->Records[0U]
					== application::git_rename_pair{
						.LeftPath  = "b.cpp",
						.RightPath = "c.cpp",
					},
			"raw scan filters unrelated renames before applying the retained bound");

		auto overBound = std::string{ };
		for (auto index = std::size_t{ 0U };
			 index <= application::maximum_git_rename_pair_records;
			 ++index) {
			overBound += record("R100", "a.cpp", "c.cpp");
		}
		write_text(output, overBound);
		require(
			adapter->find_rename_pairs(request, { }).error()
				== application::git_process_failure::standard_output_limit,
			"rename parser refuses more than the fixed retained record bound");

		auto overScanBound = std::string{ };
		for (auto index = std::size_t{ 0U };
			 index <= application::maximum_git_rename_scan_records;
			 ++index) {
			overScanBound += record(
				"R100",
				"scan-left-" + std::to_string(index) + ".cpp",
				"scan-right-" + std::to_string(index) + ".cpp");
		}
		write_text(output, overScanBound);
		require(
			adapter->find_rename_pairs(request, { }).error()
				== application::git_process_failure::standard_output_limit,
			"rename parser refuses more than the fixed raw scan bound");

		auto cancelled = std::stop_source{ };
		static_cast<void>(cancelled.request_stop());
		require(
			adapter->find_rename_pairs(request, cancelled.get_token()).error()
				== application::git_process_failure::cancelled,
			"pre-cancelled rename discovery never enters Git");
		auto invalidPath        = request;
		invalidPath.CurrentPath = "../c.cpp";
		require(
			adapter->find_rename_pairs(invalidPath, { }).error()
				== application::git_process_failure::invalid_request,
			"rename discovery refuses non-normal accepted paths before Git");

		const auto log = read_text(root.Path / "invocations.log");
		require(
			log.find("arg=diff-tree\n") != std::string::npos
				&& log.find("arg=-z\n") != std::string::npos
				&& log.find("arg=--name-status\n") != std::string::npos
				&& log.find("arg=--diff-filter=R\n") != std::string::npos
				&& log.find("arg=--find-renames=50%\n") != std::string::npos
				&& log.find("arg=--follow\n") == std::string::npos,
			"rename discovery uses the fixed local-only command and never follows history");
	}

	auto run_real_hostile_canary_contract() -> void
	{
#if defined(Q_OS_UNIX)
		temporary_root root{ "git-real-hostile" };
		const auto     marker      = root.Path / "repository-executable-ran";
		const auto     traceMarker = root.Path / "ambient-trace-ran";
		const auto     canary      = root.Path / "hostile-command";
		write_executable_canary(canary, marker, "ambient-command");

		const auto hostileHooks         = root.Path / "ambient-hooks";
		const auto hostileTemplates     = root.Path / "ambient-templates";
		const auto hostileTemplateHooks = hostileTemplates / "hooks";
		const auto hostileHome          = root.Path / "ambient-home";
		const auto hostileXdgGit        = root.Path / "ambient-xdg" / "git";
		const auto hostileBin           = root.Path / "ambient-bin";
		for (const auto& directory : {
				 hostileHooks,
				 hostileTemplateHooks,
				 hostileHome,
				 hostileXdgGit,
				 hostileBin }) {
			std::filesystem::create_directories(directory);
			std::filesystem::permissions(
				directory,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace);
		}
		write_executable_canary(
			hostileHooks / "reference-transaction",
			marker,
			"ambient-hook");
		write_executable_canary(
			hostileTemplateHooks / "reference-transaction",
			marker,
			"ambient-template-hook");
		for (const auto* name : {
				 "git-lfs",
				 "ssh",
				 "editor",
				 "pager" }) {
			const auto executable = hostileBin / name;
			std::filesystem::copy_file(canary, executable);
			std::filesystem::permissions(
				executable,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace);
		}

		const auto hostileAttributes = root.Path / "ambient-attributes";
		write_text(
			hostileAttributes,
			"*.txt filter=lfs diff=bpr\n");
		const auto hostileConfigText = "[core]\n"
									   "\thooksPath = "
			+ hostileHooks.string() + "\n"
									  "\tfsmonitor = !"
			+ canary.string() + " fsmonitor\n"
								"\teditor = "
			+ canary.string() + " editor\n"
								"\tpager = "
			+ canary.string() + " pager\n"
								"\tattributesFile = "
			+ hostileAttributes.string() + "\n"
										   "[credential]\n"
										   "\thelper = !"
			+ canary.string() + " credential\n"
								"[filter \"lfs\"]\n"
								"\tprocess = "
			+ canary.string() + " filter-process\n"
								"\tsmudge = "
			+ canary.string() + " smudge\n"
								"\tclean = "
			+ canary.string() + " clean\n"
								"\trequired = true\n"
								"[diff]\n"
								"\texternal = "
			+ canary.string() + " external-diff\n"
								"[diff \"bpr\"]\n"
								"\ttextconv = "
			+ canary.string() + " textconv\n"
								"[submodule]\n"
								"\trecurse = true\n"
								"[protocol]\n"
								"\tallow = always\n"
								"[protocol \"file\"]\n"
								"\tallow = always\n"
								"[protocol \"ext\"]\n"
								"\tallow = always\n"
								"[protocol \"ssh\"]\n"
								"\tallow = always\n"
								"[pager]\n"
								"\tshow = "
			+ canary.string() + " pager-show\n"
								"[maintenance]\n"
								"\tauto = true\n";
		const auto systemConfig = root.Path / "ambient-system-config";
		const auto globalConfig = root.Path / "ambient-global-config";
		write_text(systemConfig, hostileConfigText);
		write_text(globalConfig, hostileConfigText);
		write_text(hostileHome / ".gitconfig", hostileConfigText);
		write_text(hostileXdgGit / "config", hostileConfigText);

		scoped_environment environment;
		environment.set("HOME", hostileHome);
		environment.set(
			"XDG_CONFIG_HOME",
			root.Path / "ambient-xdg");
		environment.set("GIT_CONFIG_SYSTEM", systemConfig);
		environment.set("GIT_CONFIG_GLOBAL", globalConfig);
		environment.set("GIT_ATTR_SYSTEM", hostileAttributes);
		environment.set("GIT_TEMPLATE_DIR", hostileTemplates);
		environment.set("GIT_ASKPASS", canary);
		environment.set("SSH_ASKPASS", canary);
		environment.set(
			"SSH_ASKPASS_REQUIRE",
			QByteArray{ "force" });
		environment.set("GIT_SSH", canary);
		environment.set("GIT_SSH_COMMAND", canary);
		environment.set("GIT_PROXY_COMMAND", canary);
		environment.set("GIT_EDITOR", canary);
		environment.set("GIT_SEQUENCE_EDITOR", canary);
		environment.set("GIT_PAGER", canary);
		environment.set("PAGER", canary);
		environment.set("GIT_EXTERNAL_DIFF", canary);
		environment.set("GIT_TRACE", traceMarker);
		environment.set("GIT_TRACE2", traceMarker);
		environment.set("GIT_TRACE2_EVENT", traceMarker);
		environment.set("GIT_TRACE2_PERF", traceMarker);
		environment.set(
			"GIT_CONFIG_COUNT",
			QByteArray{ "1" });
		environment.set(
			"GIT_CONFIG_KEY_0",
			QByteArray{ "core.hooksPath" });
		environment.set(
			"GIT_CONFIG_VALUE_0",
			hostileHooks);
		environment.set(
			"GIT_ALTERNATE_OBJECT_DIRECTORIES",
			root.Path / "ambient-alternates");
		environment.set(
			"GIT_OBJECT_DIRECTORY",
			root.Path / "ambient-objects");
		environment.set(
			"GIT_REPLACE_REF_BASE",
			QByteArray{ "refs/ambient-replace" });
		environment.set(
			"GIT_ALLOW_PROTOCOL",
			QByteArray{ "file:ext:ssh" });
		environment.set(
			"GIT_PROTOCOL_FROM_USER",
			QByteArray{ "1" });
		environment.set(
			"GIT_TERMINAL_PROMPT",
			QByteArray{ "1" });
		environment.set(
			"PATH",
			hostileBin);

		auto adapter = make_adapter(
			std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE },
			root.Path);
		const auto repository = repository_path(root.Path, '5');
		initialize_repository(
			*adapter,
			repository,
			application::git_hash_algorithm::sha1);
		require(
			!std::filesystem::exists(
				repository / "hooks" / "reference-transaction"),
			"ambient template hooks are not copied");

		const auto operation = make_operation(0x55U);
		write_spool(
			*adapter,
			operation,
			std::as_bytes(std::span{ sha1_pack }));
		const auto pack = object<application::git_pack_id>(
			sha1_pack_hex,
			application::git_hash_algorithm::sha1);
		require(
			adapter
				->index_pack(
					{
						.Repository        = repository,
						.Operation         = operation,
						.SpoolBytes        = sha1_pack.size(),
						.MaximumInputBytes = sha1_pack.size(),
						.ExpectedPack      = pack,
					},
					{ })
				.has_value(),
			"real Git imports under the hostile parent environment");
		const auto commit = object<application::git_commit_id>(
			sha1_commit_hex,
			application::git_hash_algorithm::sha1);
		require(
			adapter
				->inspect_commit(
					{ .Repository = repository, .Commit = commit },
					{ })
				.has_value(),
			"real object inspection ignores ambient execution policy");
		require(
			adapter
					->is_ancestor(
						{
							.Repository = repository,
							.Ancestor   = commit,
							.Descendant = commit,
						},
						{ })
				== application::git_ancestry::ancestor,
			"real ancestry ignores ambient execution policy");

		std::filesystem::create_directories(repository / "hooks");
		std::filesystem::create_directories(repository / "info");
		write_executable_canary(
			repository / "hooks" / "reference-transaction",
			marker,
			"repository-hook");
		write_text(
			repository / "info" / "attributes",
			"*.txt filter=lfs diff=bpr\n");
		const application::git_staging_ref ref{
			.Operation = operation,
			.Endpoint  = application::git_private_ref_endpoint::base,
		};
		const std::array<application::git_ref_mutation, 1U> create{
			application::git_ref_write{
				.Ref           = ref,
				.DesiredObject = commit,
				.ExpectedOld   = application::git_ref_expected_absent{ },
			}
		};
		require(
			adapter
				->update_refs(
					{ .Repository = repository, .Mutations = create },
					{ })
				.has_value(),
			"real ref transaction ignores repository executables");
		require(
			!std::filesystem::exists(marker)
				&& !std::filesystem::exists(traceMarker),
			"ambient and repository execution canaries have zero invocations");

		const auto alternates = repository / "objects" / "info" / "alternates";
		write_text(
			alternates,
			(root.Path / "ambient-alternates").string() + "\n");
		require(
			adapter
					->inspect_commit(
						{ .Repository = repository, .Commit = commit },
						{ })
					.error()
				== application::git_process_failure::invalid_repository,
			"alternate object store is rejected before Git");
		require(
			std::filesystem::remove(alternates),
			"remove exact temporary alternates canary");

		const auto replaceRoot = repository / "refs" / "replace";
		std::filesystem::create_directories(replaceRoot);
		write_text(replaceRoot / std::string{ sha1_commit_hex }, sha1_commit_hex);
		require(
			adapter
					->inspect_commit(
						{ .Repository = repository, .Commit = commit },
						{ })
					.error()
				== application::git_process_failure::invalid_repository,
			"replace objects are rejected before Git");
		std::error_code cleanupError;
		std::filesystem::remove_all(replaceRoot, cleanupError);
		require(
			!cleanupError,
			"remove exact temporary replace-ref canary");
		require(
			!std::filesystem::exists(marker)
				&& !std::filesystem::exists(traceMarker),
			"rejected repository canaries launch no process");
#endif
	}

	auto fake_index_request(
		application::git_process_port&             aDapter,
		const std::filesystem::path&               aRepository,
		const application::git_operation_identity& aOperation,
		const std::string_view                     aInput)
		-> application::git_process_result<
			application::git_index_pack_success>
	{
		write_spool(
			aDapter,
			aOperation,
			std::as_bytes(std::span{ aInput }));
		return aDapter.index_pack(
			{
				.Repository        = aRepository,
				.Operation         = aOperation,
				.SpoolBytes        = aInput.size(),
				.MaximumInputBytes = aInput.size(),
				.ExpectedPack      = object<application::git_pack_id>(
					sha1_pack_hex,
					application::git_hash_algorithm::sha1),
			},
			{ });
	}

	auto run_hostile_process_contract() -> void
	{
		temporary_root root{ "git-hostile" };
		// The shared helper, not an inline copy: on Windows the fake's Qt has
		// to travel beside it (BPR-0437).
		const auto fakeGitPath = make_fake_git_executable(root.Path);

		const auto hostileConfig = root.Path / "hostile-global-config";
		write_text(
			hostileConfig,
			"[credential]\n\thelper = !false\n"
			"[core]\n\thooksPath = /tmp/bpr-hostile-hooks\n");
		scoped_environment environment;
		environment.set(
			"BPR_PARENT_SECRET",
			QByteArray{ "synthetic-parent-secret" });
		environment.set(
			"GIT_CONFIG_GLOBAL",
			QByteArray::fromStdString(hostileConfig.string()));
		environment.set(
			"GIT_CONFIG_SYSTEM",
			QByteArray{ "/tmp/bpr-hostile-system-config" });
		environment.set(
			"GIT_ATTR_SYSTEM",
			QByteArray{ "/tmp/bpr-hostile-system-attributes" });
		environment.set(
			"GIT_TEMPLATE_DIR",
			QByteArray{ "/tmp/bpr-hostile-templates" });
		environment.set(
			"GIT_ASKPASS",
			QByteArray{ "/tmp/bpr-hostile-askpass" });
		environment.set(
			"SSH_ASKPASS",
			QByteArray{ "/tmp/bpr-hostile-ssh-askpass" });
		environment.set(
			"GIT_SSH_COMMAND",
			QByteArray{ "/tmp/bpr-hostile-ssh" });
		environment.set(
			"GIT_EDITOR",
			QByteArray{ "/tmp/bpr-hostile-editor" });
		environment.set(
			"GIT_PAGER",
			QByteArray{ "/tmp/bpr-hostile-pager" });
		environment.set(
			"GIT_EXTERNAL_DIFF",
			QByteArray{ "/tmp/bpr-hostile-diff" });
		environment.set("GIT_TRACE", QByteArray{ "1" });
		environment.set("GIT_TRACE2", QByteArray{ "1" });
		environment.set(
			"GIT_ALTERNATE_OBJECT_DIRECTORIES",
			QByteArray{ "/tmp/bpr-hostile-alternates" });
		environment.set(
			"GIT_REPLACE_REF_BASE",
			QByteArray{ "refs/bpr-hostile-replace" });
		environment.set(
			"GIT_ALLOW_PROTOCOL",
			QByteArray{ "file:ext:ssh" });
		environment.set(
			"HTTPS_PROXY",
			QByteArray{ "http://synthetic.invalid" });

		auto       adapter    = make_adapter(fakeGitPath, root.Path);
		const auto repository = repository_path(root.Path, '4');
		initialize_repository(
			*adapter,
			repository,
			application::git_hash_algorithm::sha1);
		const auto operation = make_operation(0x44U);

		constexpr std::size_t slowSize = 2U * 1024U * 1024U;
		auto                  slow     = std::string{
			"BPR_SLOW_INPUT:" + std::to_string(slowSize) + "\n"
		};
		slow.resize(slowSize, 'z');
		const auto slowResult = fake_index_request(
			*adapter,
			repository,
			operation,
			slow);
		require(
			slowResult.has_value(),
			"large backpressured input arrives without dropped partial writes");
		const auto reverseIndex = repository / "objects" / "pack"
			/ ("pack-" + std::string{ sha1_pack_hex } + ".rev");
		write_text(reverseIndex, "hostile-reverse-index");
		require(
			fake_index_request(
				*adapter,
				repository,
				operation,
				"BPR_REV_PRESENT")
					.error()
				== application::git_process_failure::invalid_repository,
			"unexpected reverse index fails exact on-disk validation");
		require(
			std::filesystem::remove(reverseIndex),
			"remove exact temporary reverse-index canary");
		require(
			fake_index_request(
				*adapter,
				repository,
				operation,
				"BPR_BIG_OUTPUT")
					.error()
				== application::git_process_failure::standard_output_limit,
			"standard output limit");
		const auto bigError = fake_index_request(
			*adapter,
			repository,
			operation,
			"BPR_BIG_ERROR");
		require(
			!bigError.has_value()
				&& bigError.error()
					== application::git_process_failure::standard_error_limit
				&& bigError.error().Detail.empty(),
			"standard error limit remains textless rather than retaining partial stderr");
		require(
			fake_index_request(
				*adapter,
				repository,
				operation,
				"BPR_MALFORMED")
					.error()
				== application::git_process_failure::malformed_output,
			"exact pack output grammar");

		write_spool(
			*adapter,
			operation,
			std::as_bytes(std::span{ std::string_view{ "BPR_BLOCK" } }));
		// [[BPR-1121]]. Until the calls below are joined, unwinding would destroy a
		// joinable thread, and they wait on a cancellation that comes after the
		// checks in between; so a failure in this window exits, as it always did.
		auto untilJoined = bpr::tests::exit_on_failure{ };

		std::stop_source cancellation;
		std::optional<
			application::git_process_result<
				application::git_index_pack_success>>
					cancelled;
		std::thread call{
			[&] {
				cancelled = adapter->index_pack(
					{
						.Repository        = repository,
						.Operation         = operation,
						.SpoolBytes        = 9U,
						.MaximumInputBytes = 9U,
						.ExpectedPack      = object<application::git_pack_id>(
							sha1_pack_hex,
							application::git_hash_algorithm::sha1),
					},
					cancellation.get_token());
			}
		};
		std::this_thread::sleep_for(std::chrono::milliseconds{ 150 });

#if defined(Q_OS_UNIX)
		const auto swappedOperation = make_operation(0x66U);
		write_spool(
			*adapter,
			swappedOperation,
			std::as_bytes(std::span{ sha1_pack }));
		const auto swappedSpool = adapter->pack_spool_path(swappedOperation);
		require(
			swappedSpool.has_value(),
			"derive queued spool swap path");
		const auto swappedTarget = root.Path / "swapped-pack-target";
		write_bytes(
			swappedTarget,
			std::as_bytes(std::span{ sha1_pack }));
		std::optional<
			application::git_process_result<
				application::git_index_pack_success>>
					swapped;
		std::thread swappedCall{
			[&] {
				swapped = adapter->index_pack(
					{
						.Repository        = repository,
						.Operation         = swappedOperation,
						.SpoolBytes        = sha1_pack.size(),
						.MaximumInputBytes = sha1_pack.size(),
						.ExpectedPack      = object<application::git_pack_id>(
							sha1_pack_hex,
							application::git_hash_algorithm::sha1),
					},
					{ });
			}
		};
		std::this_thread::sleep_for(std::chrono::milliseconds{ 100 });
		require(
			std::filesystem::remove(*swappedSpool),
			"remove validated queued spool");
		std::filesystem::create_symlink(
			swappedTarget,
			*swappedSpool);
#endif

		cancellation.request_stop();
		call.join();
#if defined(Q_OS_UNIX)
		swappedCall.join();
#endif
		untilJoined.end();
		require(
			cancelled.has_value()
				&& !cancelled->has_value()
				&& cancelled->error()
					== application::git_process_failure::cancelled,
			"external stop token cancels blocked Git");
#if defined(Q_OS_UNIX)
		require(
			swapped.has_value() && !swapped->has_value()
				&& swapped->error()
					== application::git_process_failure::standard_input,
			"queued spool swap is rejected by no-follow handle validation");
#endif
		std::this_thread::sleep_for(std::chrono::milliseconds{ 1800 });
		require(
			!std::filesystem::exists(root.Path / "descendant-survived"),
			"cancel kills descendant process group");

		adapter.reset();
		const auto log = read_text(root.Path / "invocations.log");
		for (const auto forbidden : {
				 "synthetic-parent-secret",
				 "BPR_PARENT_SECRET",
				 "GIT_ASKPASS",
				 "SSH_ASKPASS",
				 "GIT_SSH_COMMAND",
				 "GIT_EDITOR",
				 "GIT_PAGER",
				 "GIT_EXTERNAL_DIFF",
				 "GIT_TRACE",
				 "GIT_TRACE2",
				 "GIT_ALTERNATE_OBJECT_DIRECTORIES",
				 "GIT_REPLACE_REF_BASE",
				 "GIT_ALLOW_PROTOCOL",
				 "HTTPS_PROXY",
				 "bpr-hostile-system-config",
				 "bpr-hostile-system-attributes",
				 "bpr-hostile-templates" }) {
			require(
				log.find(forbidden) == std::string::npos,
				"ambient process/config/execution input omitted");
		}
		require(
			log.find("env=GIT_CONFIG_NOSYSTEM=1") != std::string::npos
				&& log.find("env=GIT_TERMINAL_PROMPT=0")
					!= std::string::npos
				&& log.find(
					   "env=GIT_CONFIG_SYSTEM="
					   + (root.Path / "config-system").string())
					!= std::string::npos
				&& log.find(
					   "env=GIT_CONFIG_GLOBAL="
					   + (root.Path / "config-global").string())
					!= std::string::npos
				&& log.find(
					   "env=GIT_TEMPLATE_DIR="
					   + (root.Path / "templates").string())
					!= std::string::npos
				&& log.find(
					   "env=HOME="
					   + (root.Path / "home").string())
					!= std::string::npos
				&& log.find(
					   "env=XDG_CONFIG_HOME="
					   + (root.Path / "xdg").string())
					!= std::string::npos
				&& log.find(
					   "cwd="
					   + (root.Path / "work").string())
					!= std::string::npos,
			"minimal isolated environment and non-repository cwd");
		require(
			log.find("arg=fetch-pack\n") == std::string::npos
				&& log.find("arg=upload-pack\n") == std::string::npos
				&& log.find("arg=clone\n") == std::string::npos
				&& log.find("arg=checkout\n") == std::string::npos
				&& log.find("arg=diff\n") == std::string::npos
				&& log.find("arg=submodule\n") == std::string::npos
				&& log.find("arg=lfs\n") == std::string::npos
				&& log.find("arg=maintenance\n") == std::string::npos
				&& log.find("arg=gc\n") == std::string::npos
				&& log.find("http://") == std::string::npos
				&& log.find("https://") == std::string::npos,
			"no network, worktree, filter, submodule, diff, or maintenance verb reaches Git");
		require(
			log.find(
				"arg=-c\narg=core.fsync=all\narg=-c\n"
				"arg=core.fsyncMethod=fsync")
				!= std::string::npos,
			"durability options have canonical order");
	}

	auto run_capability_probe_cleanup_contract() -> void
	{
		const auto entryCount =
			[](const std::filesystem::path& aDirectory) {
				return static_cast<std::size_t>(
					std::distance(
						std::filesystem::directory_iterator{ aDirectory },
						std::filesystem::directory_iterator{ }));
			};
		const auto runFailure =
			[](const std::string_view aLabel,
			   const std::string_view aMarker) {
				temporary_root root{ aLabel };
				const auto     fakeGitPath = make_fake_git_executable(root.Path);
				write_text(root.Path / aMarker, "induced probe failure");

				const auto adapter = git_adapter::make_installed_git_process({
					.GitExecutable     = fakeGitPath,
					.IsolationRoot     = root.Path,
					.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
				});
				require(
					!adapter.has_value()
						&& adapter.error()
							== application::git_process_failure::
								unsupported_git,
					"induced capability-probe failure is rejected");
				require(
					std::filesystem::is_empty(
						root.Path / "repositories" / "v1")
						&& std::filesystem::is_empty(
							root.Path / "incoming" / "v1"),
					"failed capability probe leaves no repository or spool residue");
			};

		runFailure(
			"git-probe-init-cleanup",
			"fail-capability-probe-after-init");
		runFailure(
			"git-probe-index-cleanup",
			"fail-capability-probe-index-pack");

		{
			temporary_root root{ "git-probe-success-cleanup" };
			const auto     fakeGitPath = make_fake_git_executable(root.Path);
			auto           adapter     = make_adapter(fakeGitPath, root.Path);
			require(
				std::filesystem::is_empty(
					root.Path / "repositories" / "v1")
					&& std::filesystem::is_empty(
						root.Path / "incoming" / "v1"),
				"successful capability probes leave no repository or spool residue");
			adapter.reset();
		}

		{
			temporary_root root{ "git-probe-collision" };
			const auto     fakeGitPath  = make_fake_git_executable(root.Path);
			const auto     repositories = root.Path / "repositories" / "v1";
			const auto     incoming     = root.Path / "incoming" / "v1";
			std::filesystem::create_directories(repositories);
			std::filesystem::create_directories(incoming);
			for (const auto& directory : {
					 root.Path / "repositories",
					 repositories,
					 root.Path / "incoming",
					 incoming }) {
				std::filesystem::permissions(
					directory,
					std::filesystem::perms::owner_all,
					std::filesystem::perm_options::replace);
			}
			std::string collisionIdentity;
			collisionIdentity.reserve(64U);
			for (std::size_t index = 0U; index < 32U; ++index) {
				collisionIdentity += "0c";
			}
			const auto collisionRepository = repositories / (collisionIdentity + ".git");
			const auto collisionSpool      = incoming / (collisionIdentity + ".pack.part");
			std::filesystem::create_directory(collisionRepository);
			std::filesystem::permissions(
				collisionRepository,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace);
			write_text(
				collisionRepository / "collision-canary",
				"repository-canary");
			write_text(collisionSpool, "spool-canary");
			write_text(
				root.Path / "inject-probe-collision",
				"first candidate only");

			auto adapter = make_adapter(fakeGitPath, root.Path);
			require(
				read_text(
					collisionRepository / "collision-canary")
						== "repository-canary"
					&& read_text(collisionSpool) == "spool-canary",
				"preexisting probe collisions are neither overwritten nor deleted");
			require(
				entryCount(repositories) == 1U
					&& entryCount(incoming) == 1U,
				"probe retries a collision and cleans only its new artifacts");
			adapter.reset();
		}

		{
			temporary_root root{ "git-probe-quarantine-destination" };
			const auto     fakeGitPath = make_fake_git_executable(root.Path);
			write_text(
				root.Path / "inject-probe-quarantine-destination",
				"race both no-replace destinations");
			auto       adapter          = make_adapter(fakeGitPath, root.Path);
			const auto repositories     = root.Path / "repositories" / "v1";
			const auto incoming         = root.Path / "incoming" / "v1";
			const auto repositoryCanary = repositories
				/ ".bpr-cleanup-destination-repository"
				/ "destination-canary";
			const auto spoolCanary = incoming / ".bpr-cleanup-destination-spool";
			require(
				read_text(repositoryCanary)
						== "quarantine-repository-canary"
					&& read_text(spoolCanary)
						== "quarantine-spool-canary",
				"exclusive quarantine rename preserves raced destinations");
			require(
				entryCount(repositories) == 1U
					&& entryCount(incoming) == 1U,
				"probe retries quarantine destination without owned residue");
			adapter.reset();
		}

		{
			temporary_root root{ "git-probe-post-create-substitution" };
			const auto     fakeGitPath = make_fake_git_executable(root.Path);
			write_text(
				root.Path / "inject-probe-post-create-substitution",
				"replace both exact artifact names");
			const auto adapter = git_adapter::make_installed_git_process({
				.GitExecutable     = fakeGitPath,
				.IsolationRoot     = root.Path,
				.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
			});
			require(
				!adapter.has_value()
					&& adapter.error()
						== application::git_process_failure::
							unsupported_git,
				"post-creation substitution fails the capability probe closed");

			const auto repositories        = root.Path / "repositories" / "v1";
			const auto incoming            = root.Path / "incoming" / "v1";
			const auto displacedRepository = repositories / ".displaced-owned-probe.git";
			const auto displacedSpool      = incoming / ".displaced-owned-probe.pack.part";
			require(
				std::filesystem::is_directory(displacedRepository)
					&& std::filesystem::is_regular_file(displacedSpool),
				"displaced owned probe artifacts remain quarantined");

			auto replacementRepositories = std::size_t{ 0U };
			for (const auto& entry :
				 std::filesystem::directory_iterator{ repositories }) {
				if (entry.path() == displacedRepository) {
					continue;
				}
				require(
					read_text(entry.path() / "replacement-canary")
						== "replacement-repository-canary",
					"replacement repository canary survives cleanup");
				++replacementRepositories;
			}
			auto replacementSpools = std::size_t{ 0U };
			for (const auto& entry :
				 std::filesystem::directory_iterator{ incoming }) {
				if (entry.path() == displacedSpool) {
					continue;
				}
				require(
					read_text(entry.path())
						== "replacement-spool-canary",
					"replacement spool canary survives cleanup");
				++replacementSpools;
			}
			require(
				replacementRepositories == 1U
					&& replacementSpools == 1U
					&& entryCount(repositories) == 2U
					&& entryCount(incoming) == 2U,
				"identity mismatch preserves replacements and displaced owners");
		}

		{
			temporary_root root{ "git-probe-reap-retain" };
			const auto     fakeGitPath = make_fake_git_executable(root.Path);
			write_text(
				root.Path / "inject-probe-reap-failure",
				"retain exact probe boundary");
			const auto adapter = git_adapter::make_installed_git_process({
				.GitExecutable     = fakeGitPath,
				.IsolationRoot     = root.Path,
				.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
			});
			require(
				!adapter.has_value()
					&& adapter.error()
						== application::git_process_failure::reap_failure,
				"injected probe reap failure remains distinguishable");
			const auto repositories = root.Path / "repositories" / "v1";
			const auto incoming     = root.Path / "incoming" / "v1";
			require(
				entryCount(repositories) == 1U
					&& entryCount(incoming) == 1U
					&& std::filesystem::is_directory(
						*std::filesystem::directory_iterator{ repositories })
					&& std::filesystem::is_regular_file(
						*std::filesystem::directory_iterator{ incoming }),
				"reap failure retains the probe repository and spool quarantine");
		}
	}

	/// [[BPR-1842]]. A second process over the same Git and isolation root
	/// reuses the first one's admission and launches nothing to admit it; a
	/// Git whose file changed is admitted again from nothing.
	auto run_admission_reuse_contract() -> void
	{
		temporary_root root{ "git-admission-reuse" };
		const auto     fakeGitPath = make_fake_git_executable(root.Path);
		const auto     admissions  = git_adapter::make_installed_git_admissions();
		const auto     launches    = [&root] {
			const auto log = root.Path / "invocations.log";
			if (!std::filesystem::exists(log)) {
				return std::size_t{ 0U };
			}
			const auto text  = read_text(log);
			auto       count = std::size_t{ 0U };
			for (auto at = text.find("BEGIN\n"); at != std::string::npos; at = text.find("BEGIN\n", at + 1U)) {
				++count;
			}
			return count;
		};
		const auto make = [&] {
			return git_adapter::make_installed_git_process({
				.GitExecutable     = fakeGitPath,
				.IsolationRoot     = root.Path,
				.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
				.Admissions        = admissions,
			});
		};
		auto first = make();
		require(first.has_value(), "the first process is admitted by launching Git");
		const auto installation = (*first)->installation();
		const auto admitted     = launches();
		require(admitted > 0U, "admission launches Git");
		first->reset();
		auto second = make();
		require(second.has_value() && launches() == admitted && (*second)->installation() == installation,
				"a second process over the same Git and root launches nothing to admit it");
		second->reset();
		std::filesystem::last_write_time(fakeGitPath, std::filesystem::last_write_time(fakeGitPath) + std::chrono::hours{ 1 });
		auto third = make();
		require(third.has_value() && launches() > admitted, "a Git whose file changed is admitted again from nothing");
	}

	auto run_factory_cancellation_contract() -> void
	{
		{
			temporary_root   root{ "git-factory-pre-cancel" };
			const auto       fakeGitPath = make_fake_git_executable(root.Path);
			std::stop_source cancellation;
			cancellation.request_stop();
			const auto adapter = git_adapter::make_installed_git_process(
				{
					.GitExecutable     = fakeGitPath,
					.IsolationRoot     = root.Path,
					.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
				},
				cancellation.get_token());
			require(
				!adapter.has_value()
					&& adapter.error()
						== application::git_process_failure::cancelled,
				"pre-cancelled factory returns typed cancellation");
			require(
				!std::filesystem::exists(root.Path / "home")
					&& !std::filesystem::exists(
						root.Path / "repositories")
					&& !std::filesystem::exists(
						root.Path / "invocations.log"),
				"pre-cancelled factory creates no isolation topology or child");
		}

		temporary_root root{ "git-factory-live-cancel" };
		const auto     fakeGitPath = make_fake_git_executable(root.Path);
		write_text(
			root.Path / "block-capability-probe-index-pack",
			"block exact probe command");
		const auto configuration = git_adapter::installed_git_process_configuration{
			.GitExecutable     = fakeGitPath,
			.IsolationRoot     = root.Path,
			.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
		};
		// [[BPR-1121]]. Until the calls below are joined, unwinding would destroy a
		// joinable thread, and they wait on a cancellation that comes after the
		// checks in between; so a failure in this window exits, as it always did.
		auto untilJoined = bpr::tests::exit_on_failure{ };

		using factory_result = decltype(git_adapter::make_installed_git_process(configuration));
		std::optional<factory_result> probing;
		std::optional<factory_result> waiting;
		std::stop_source              probeCancellation;
		std::stop_source              waiterCancellation;
		std::thread                   probe{
			[&] {
				probing.emplace(
					git_adapter::make_installed_git_process(
						configuration,
						probeCancellation.get_token()));
			}
		};
		const auto waitFor =
			[](const auto& aPredicate) {
				const auto deadline = std::chrono::steady_clock::now()
					+ std::chrono::seconds{ 5 };
				while (
					!aPredicate()
					&& std::chrono::steady_clock::now() < deadline) {
					std::this_thread::sleep_for(
						std::chrono::milliseconds{ 10 });
				}
				return aPredicate();
			};
		require(
			waitFor(
				[&] {
					return std::filesystem::exists(
						root.Path / "capability-probe-block-started");
				}),
			"first factory reaches the cancellable capability probe");

		std::thread waiter{
			[&] {
				waiting.emplace(
					git_adapter::make_installed_git_process(
						configuration,
						waiterCancellation.get_token()));
			}
		};
		require(
			waitFor(
				[&] {
					const auto log   = read_text(root.Path / "invocations.log");
					const auto first = log.find("arg=--version\n");
					return first != std::string::npos
						&& log.find(
							   "arg=--version\n",
							   first + 1U)
						!= std::string::npos;
				}),
			"second factory reaches the process-boundary lock wait");
		waiterCancellation.request_stop();
		waiter.join();
		require(
			waiting.has_value()
				&& !waiting->has_value()
				&& waiting->error()
					== application::git_process_failure::cancelled,
			"boundary-lock wait returns typed cancellation");

		probeCancellation.request_stop();
		probe.join();
		untilJoined.end();
		require(
			probing.has_value()
				&& !probing->has_value()
				&& probing->error()
					== application::git_process_failure::cancelled,
			"live capability child cancellation returns typed cancellation");
		require(
			std::filesystem::is_empty(
				root.Path / "repositories" / "v1")
				&& std::filesystem::is_empty(
					root.Path / "incoming" / "v1"),
			"cancelled probe exact-cleans owned repository and spool");
	}

	auto run_input_validation_contract() -> void
	{
		application::git_pack_id invalid{ };
		invalid.Algorithm      = static_cast<application::git_hash_algorithm>(0xffU);
		invalid.Digest.front() = 1U;
		require(
			!application::valid(invalid),
			"invalid hash algorithm is rejected");

		temporary_root root{ "git-input" };
		auto           adapter = make_adapter(
			std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE },
			root.Path);
		const auto outside = root.Path / (std::string(64U, 'a') + ".git");
		require(
			adapter
					->initialize_bare_repository(
						{
							.Repository = outside,
							.Algorithm  = application::git_hash_algorithm::sha1,
						},
						{ })
					.error()
				== application::git_process_failure::invalid_request,
			"repository path authority cannot escape repositories/v1");
	}

	auto run_isolation_symlink_contract() -> void
	{
#if defined(Q_OS_UNIX)
		temporary_root root{ "git-isolation-symlink" };
		const auto     executable = std::filesystem::canonical(
			std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE });
		const auto outsideDirectory   = root.Path / "outside-directory";
		const auto directoryIsolation = root.Path / "directory-isolation";
		std::filesystem::create_directory(outsideDirectory);
		std::filesystem::create_directory(directoryIsolation);
		std::filesystem::permissions(
			outsideDirectory,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
		std::filesystem::permissions(
			directoryIsolation,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
		const auto directorySentinel = outsideDirectory / "sentinel";
		write_text(directorySentinel, "unchanged-directory-target");
		std::filesystem::create_directory_symlink(
			outsideDirectory,
			directoryIsolation / "home");
		const auto rejectedDirectory = git_adapter::make_installed_git_process(
			{
				.GitExecutable     = executable,
				.IsolationRoot     = std::filesystem::canonical(directoryIsolation),
				.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
			});
		require(
			!rejectedDirectory.has_value()
				&& rejectedDirectory.error()
					== application::git_process_failure::
						invalid_configuration,
			"preexisting isolation directory symlink fails closed");
		require(
			read_text(directorySentinel)
					== "unchanged-directory-target"
				&& !std::filesystem::exists(
					directoryIsolation / "xdg"),
			"directory symlink target and remaining topology are untouched");

		const auto outsideFile = root.Path / "outside-file";
		write_text(outsideFile, "unchanged-file-target");
		const auto fileIsolation = root.Path / "file-isolation";
		std::filesystem::create_directory(fileIsolation);
		std::filesystem::permissions(
			fileIsolation,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
		std::filesystem::create_symlink(
			outsideFile,
			fileIsolation / "config-system");
		const auto rejectedFile = git_adapter::make_installed_git_process(
			{
				.GitExecutable     = executable,
				.IsolationRoot     = std::filesystem::canonical(fileIsolation),
				.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
			});
		require(
			!rejectedFile.has_value()
				&& rejectedFile.error()
					== application::git_process_failure::
						invalid_configuration,
			"preexisting isolation file symlink fails closed");
		require(
			read_text(outsideFile) == "unchanged-file-target"
				&& !std::filesystem::exists(fileIsolation / "home"),
			"file symlink target and isolation topology are untouched");

		const auto contentIsolation = root.Path / "content-isolation";
		std::filesystem::create_directory(contentIsolation);
		std::filesystem::permissions(
			contentIsolation,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
		const auto existingConfig = contentIsolation / "config-system";
		write_text(existingConfig, "must-not-be-truncated");
		const auto rejectedContent = git_adapter::make_installed_git_process(
			{
				.GitExecutable     = executable,
				.IsolationRoot     = std::filesystem::canonical(contentIsolation),
				.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
			});
		require(
			!rejectedContent.has_value()
				&& rejectedContent.error()
					== application::git_process_failure::
						invalid_configuration
				&& read_text(existingConfig)
					== "must-not-be-truncated"
				&& !std::filesystem::exists(
					contentIsolation / "home"),
			"nonempty isolation policy file is rejected before any mutation");

		const auto policyIsolation = root.Path / "policy-isolation";
		std::filesystem::create_directories(
			policyIsolation / "hooks");
		std::filesystem::permissions(
			policyIsolation,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
		std::filesystem::permissions(
			policyIsolation / "hooks",
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
		const auto policyMarker = root.Path / "policy-hook-ran";
		write_executable_canary(
			policyIsolation / "hooks" / "reference-transaction",
			policyMarker,
			"preexisting-policy-hook");
		const auto rejectedPolicy = git_adapter::make_installed_git_process(
			{
				.GitExecutable     = executable,
				.IsolationRoot     = std::filesystem::canonical(policyIsolation),
				.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
			});
		require(
			!rejectedPolicy.has_value()
				&& rejectedPolicy.error()
					== application::git_process_failure::
						invalid_configuration,
			"nonempty persistent hook policy fails closed");
		require(
			!std::filesystem::exists(policyMarker)
				&& !std::filesystem::exists(
					policyIsolation / "home"),
			"policy hook is never launched and topology remains untouched");
#endif
	}

	// The isolation's policy files are the part of the topology the adapter
	// adopts instead of creating, and `config-global` is the one BPR-0437 made
	// load-bearing on Windows: it carries `core.longpaths`, without which Git
	// cannot create the lock directory for a staging ref beneath a cache. Both
	// the exact bytes and the exact link count of a preexisting policy file are
	// therefore contract. A hard link is the substitution attributes cannot
	// see — a regular file, owned by this user, carrying the adapter's own
	// bytes, whose only tell is that a second name reaches the same data — and
	// the adapter's one-link rule is what refuses it, the rule the cache
	// already proves for its manifest (BPR-0053).
	auto run_isolation_policy_file_contract() -> void
	{
#if defined(Q_OS_WIN)
		constexpr std::string_view expectedGlobalConfig = "[core]\n\tlongpaths = true\n";
#else
		constexpr std::string_view expectedGlobalConfig{ };
#endif
		constexpr std::string_view foreignGlobalConfig
			= "[core]\n\tlongpaths = false\n\thooksPath = /must-not-be-adopted\n";

		temporary_root root{ "git-isolation-policy-file" };
		const auto     executable = std::filesystem::canonical(
			std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE });
		const auto makeIsolation = [&root](const std::string_view aName) {
			auto path = root.Path / aName;
			std::filesystem::create_directory(path);
			std::filesystem::permissions(
				path,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace);
			return std::filesystem::canonical(path);
		};
		const auto construct =
			[&executable](const std::filesystem::path& aIsolation) {
				return git_adapter::make_installed_git_process({
					.GitExecutable     = executable,
					.IsolationRoot     = aIsolation,
					.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
				});
			};

		// The control the two rejections below are measured against: policy
		// files already holding the adapter's exact bytes are adopted, which
		// is what makes this platform's expected `config-global` text the
		// contract rather than an unobserved implementation detail.
		{
			const auto adopted = makeIsolation("adopted-policy");
			write_text(adopted / "config-system", "");
			write_text(adopted / "config-global", expectedGlobalConfig);
			write_text(adopted / "attributes-system", "");
			const auto accepted = construct(adopted);
			require(
				accepted.has_value(),
				"preexisting policy files holding the adapter's exact bytes are adopted");
			require(
				read_text(adopted / "config-global") == expectedGlobalConfig,
				"the adopted global configuration is this platform's exact expected text");
		}

#if defined(Q_OS_WIN)
		{
			const auto shared = makeIsolation("read-shared-policy");
			write_text(shared / "config-system", "");
			write_text(shared / "config-global", expectedGlobalConfig);
			write_text(shared / "attributes-system", "");
			const auto reader = ::CreateFileW((shared / "config-global").c_str(), GENERIC_READ,
											  FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
			require(reader != INVALID_HANDLE_VALUE, "a Git reader holds the valid global policy open");
			const auto accepted = construct(shared);
			const auto closed   = ::CloseHandle(reader) != 0;
			require(closed, "the policy reader closes its own handle");
			require(accepted.has_value(), "bootstrap adopts valid policy while another Git reader holds it open");
			require(read_text(shared / "config-global") == expectedGlobalConfig,
					"adoption preserves the policy bytes held by the reader");
		}
#endif

		{
			const auto readOnly = makeIsolation("read-only-policy");
			for (const auto& [name, contents] : std::array{
					 std::pair{ "config-system", std::string_view{ } },
					 std::pair{ "config-global", expectedGlobalConfig },
					 std::pair{ "attributes-system", std::string_view{ } } }) {
				write_text(readOnly / name, contents);
				std::filesystem::permissions(readOnly / name, std::filesystem::perms::owner_read,
											 std::filesystem::perm_options::replace);
			}
			const auto accepted = construct(readOnly);
			// Restore write access before the scratch root removes its files.
			for (const auto* name : { "config-system", "config-global", "attributes-system" }) {
				std::filesystem::permissions(readOnly / name, std::filesystem::perms::owner_write,
											 std::filesystem::perm_options::add);
			}
			require(accepted.has_value(), "bootstrap adopts valid read-only policy without rewriting it");
			require(read_text(readOnly / "config-global") == expectedGlobalConfig,
					"read-only policy adoption preserves its exact bytes");
		}

		// The link carries the exact bytes the adapter would have written, so
		// the link count is the only difference left to refuse it by. Adoption
		// must check the single-link identity without opening for
		// writing. The planted link and its target must survive the refusal.
		const auto outsideEmpty = root.Path / "outside-empty-policy";
		write_text(outsideEmpty, "");
		const auto hardlinked = makeIsolation("hardlinked-policy");
		std::filesystem::create_hard_link(
			outsideEmpty,
			hardlinked / "config-system");
		const auto rejectedLink = construct(hardlinked);
		require(
			!rejectedLink.has_value()
				&& rejectedLink.error()
					== application::git_process_failure::
						invalid_configuration,
			"a hardlinked isolation policy file fails closed");
		require(
			std::filesystem::hard_link_count(outsideEmpty) == 2U
				&& read_text(outsideEmpty).empty(),
			"the second link and its target survive the refusal untouched");

		const auto foreign       = makeIsolation("foreign-global-policy");
		const auto foreignGlobal = foreign / "config-global";
		write_text(foreignGlobal, foreignGlobalConfig);
		const auto rejectedGlobal = construct(foreign);
		require(
			!rejectedGlobal.has_value()
				&& rejectedGlobal.error()
					== application::git_process_failure::
						invalid_configuration
				&& read_text(foreignGlobal) == foreignGlobalConfig
				&& !std::filesystem::exists(foreign / "home"),
			"foreign global-configuration content is rejected before any mutation");
	}

	auto run_agent_workspace_parent_cleanup_contract() -> void
	{
		temporary_root root{ "git-agent-parent-cleanup" };
		const auto     makeParent = [&root](const std::string_view aName) {
			auto path = root.Path / aName;
			std::filesystem::create_directory(path);
			std::filesystem::permissions(
				path,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace);
			return std::filesystem::canonical(path);
		};

		auto exactPath = makeParent("exact-empty");
		auto exact     = git_adapter::capture_installed_agent_workspace_parent(
			exactPath);
		require(
			exact.has_value()
				&& git_adapter::remove_installed_agent_workspace_parent(*exact)
				&& !std::filesystem::exists(exactPath),
			"exact empty agent parent is removed non-recursively");

		auto substitutedPath = makeParent("substituted");
		auto substituted     = git_adapter::capture_installed_agent_workspace_parent(
			substitutedPath);
		require(substituted.has_value(), "capture substituted parent identity");
		const auto displaced = root.Path / "substituted-original";
		std::filesystem::rename(substitutedPath, displaced);
		std::filesystem::create_directory(substitutedPath);
		std::filesystem::permissions(
			substitutedPath,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace);
		write_text(substitutedPath / "substitute-canary", "preserve");
		require(
			!git_adapter::remove_installed_agent_workspace_parent(*substituted)
				&& read_text(substitutedPath / "substitute-canary") == "preserve"
				&& std::filesystem::is_directory(displaced),
			"same-path substitute and displaced original are retained");

		auto nonemptyPath = makeParent("nonempty");
		auto nonempty     = git_adapter::capture_installed_agent_workspace_parent(
			nonemptyPath);
		require(nonempty.has_value(), "capture nonempty parent identity");
		write_text(nonemptyPath / "owned-canary", "preserve");
		require(
			!git_adapter::remove_installed_agent_workspace_parent(*nonempty)
				&& read_text(nonemptyPath / "owned-canary") == "preserve"
				&& nonempty->Path == nonemptyPath,
			"nonempty exact parent is retained with its recovery capability");
	}

	auto run_process_error_detail_contract() -> void
	{
		const auto repeatedIdentityHex = [](const std::string_view aByte) {
			auto result = std::string{ };
			result.reserve(64U);
			for (auto index = 0U; index < 32U; ++index) {
				result += aByte;
			}
			return result;
		};

		{
			temporary_root root{ "git-factory-error-detail" };
			const auto     executable = make_fake_git_executable(root.Path);
			write_text(
				executable.parent_path() / "fail-bootstrap-exec-path",
				"fail exact bootstrap command");
			const auto made = git_adapter::make_installed_git_process({
				.GitExecutable     = executable,
				.IsolationRoot     = root.Path,
				.WindowsSystemRoot = bpr::tests::git_contract::windows_system_root(),
			});
			require(
				!made.has_value()
					&& made.error()
						== application::git_process_failure::nonzero_exit,
				"the installed-Git factory preserves its failing process code");
			require(
				made.error().Detail == redacted_git_diagnostic,
				"the installed-Git factory preserves the bounded redacted diagnostic");
		}

		{
			temporary_root root{ "git-error-detail" };
			auto           adapter = make_adapter(
				std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE },
				root.Path);
			const auto repository = repository_path(root.Path, '7');
			initialize_repository(
				*adapter,
				repository,
				application::git_hash_algorithm::sha1);
			const application::git_staging_ref absentRef{
				.Operation = make_operation(0x77U),
				.Endpoint  = application::git_private_ref_endpoint::base,
			};
			const std::array<application::git_ref_mutation, 1U> removeAbsent{
				application::git_ref_remove{
					.Ref         = absentRef,
					.ExpectedOld = object<application::git_commit_id>(
						sha1_commit_hex,
						application::git_hash_algorithm::sha1),
				}
			};
			const auto removed = adapter->update_refs(
				{ .Repository = repository, .Mutations = removeAbsent },
				{ });
			require(
				!removed.has_value()
					&& removed.error()
						== application::git_process_failure::nonzero_exit,
				"a real failing Git step reports a nonzero exit");
			require(
				removed.error().Detail.find("cannot lock ref")
					!= std::string::npos,
				"the nonzero exit retains Git's own diagnosis");
			require(
				removed.error().Detail.find(
					"refs/betterpullreview/v1/stage/"
					+ repeatedIdentityHex("77") + "/base")
					!= std::string::npos,
				"the retained diagnosis preserves the exact ref");
			const auto absent = adapter->inspect_ref(
				{ .Repository = repository, .Ref = absentRef },
				{ });
			require(
				absent.has_value() && !absent->has_value(),
				"a successful Git step has no error text");
		}

		{
			temporary_root root{ "git-error-detail-redaction" };
			auto           adapter = make_adapter(
				make_fake_git_executable(root.Path),
				root.Path);
			const auto repository = repository_path(root.Path, '8');
			initialize_repository(
				*adapter,
				repository,
				application::git_hash_algorithm::sha1);
			const auto operation = make_operation(0x88U);
			const auto failed    = fake_index_request(
				*adapter,
				repository,
				operation,
				"BPR_FAIL_MESSAGE");
			require(
				!failed.has_value()
					&& failed.error()
						== application::git_process_failure::nonzero_exit,
				"a remote-naming failure reports a nonzero exit");
			require(
				failed.error().Detail == redacted_git_diagnostic,
				"the URL-bearing failure retains the exact bounded redacted diagnostic");

			const auto remoteShapes = fake_index_request(
				*adapter,
				repository,
				operation,
				"BPR_REMOTE_SHAPES");
			require(
				!remoteShapes.has_value()
					&& remoteShapes.error()
						== application::git_process_failure::nonzero_exit
					&& remoteShapes.error().Detail
						== "fatal: local /tmp/user@host:dir/pack-f041bc5e.pack "
						   "remains diagnostic\n"
						   "fatal: fallback remote <redacted-url> denied\n"
						   "fatal: local reflog HEAD@{1} remains diagnostic\n",
				"local paths and reflogs remain exact while SSH-style remotes are redacted");

			const auto errorAtLimit = fake_index_request(*adapter, repository, operation, "BPR_ERROR_AT_LIMIT");
			require(!errorAtLimit.has_value() && errorAtLimit.error() == application::git_process_failure::nonzero_exit
						&& errorAtLimit.error().Detail == std::string(16U * 1024U, 'x'),
					"stderr at exactly 16 KiB preserves the diagnosis and nonzero-exit terminal");
			const auto errorOverLimit = fake_index_request(*adapter, repository, operation, "BPR_ERROR_OVER_LIMIT");
			require(!errorOverLimit.has_value() && errorOverLimit.error() == application::git_process_failure::standard_error_limit
						&& errorOverLimit.error().Detail.empty(),
					"one byte over the stderr limit refuses with no partial diagnostic");
			const auto expanded = fake_index_request(*adapter, repository, operation, "BPR_ERROR_REDACTION_EXPANSION");
			require(!expanded.has_value() && expanded.error() == application::git_process_failure::nonzero_exit
						&& expanded.error().Detail.size() == 16U * 1024U
						&& expanded.error().Detail.starts_with("<redacted-url> ")
						&& expanded.error().Detail.find("a://") == std::string::npos,
					"URL replacement expansion preserves the byte limit without raw fallback");

			const auto quiet = fake_index_request(
				*adapter,
				repository,
				operation,
				"BPR_QUIET_ERROR");
			require(
				!quiet.has_value()
					&& quiet.error()
						== application::git_process_failure::malformed_output
					&& quiet.error().Detail.empty(),
				"accepted output with stderr is malformed and textless");
			const auto exitOneError = fake_index_request(
				*adapter,
				repository,
				operation,
				"BPR_EXIT_ONE_ERROR");
			require(
				!exitOneError.has_value()
					&& exitOneError.error()
						== application::git_process_failure::malformed_output
					&& exitOneError.error().Detail.empty(),
				"an accepted index-pack exit 1 with standard error is malformed and textless");
			require(
				fake_index_request(
					*adapter,
					repository,
					operation,
					"BPR_SILENT_SUCCESS")
					.has_value(),
				"a silent accepted invocation succeeds");

			// BPR-0852: fsck's standard output becomes counts, never text.
			const auto verify = [&] {
				return adapter->verify_connectivity(
					{
						.Repository = repository,
						.Base       = object<application::git_commit_id>(std::string(40U, 'a'), application::git_hash_algorithm::sha1),
						.Head       = object<application::git_commit_id>(std::string(40U, 'b'), application::git_hash_algorithm::sha1),
					},
					{ });
			};
			const auto blobName = std::string(40U, 'c');
			write_text(
				root.Path / "fsck-output",
				"broken link from    tree " + std::string(40U, 'd') + "\n"
					+ "              to    blob " + blobName + "\n"
					+ "missing blob " + blobName + "\n"
					+ "missing commit " + std::string(40U, 'a') + "\n"
					+ "missing tree " + std::string(40U, 'd') + "\n"
					+ "missing tree " + std::string(40U, 'e') + "\n"
					+ "fatal: /private/bpr-canary https://user:bpr-canary@remote.invalid/x\n");
			const auto summarized = verify();
			require(
				!summarized.has_value()
					&& summarized.error() == application::git_process_failure::nonzero_exit
					&& summarized.error().Detail
						== "fsck reported 1 missing commit, 2 missing trees, 1 missing blob, 1 broken link, 1 other line",
				"a connectivity refusal carries fixed counts of fsck's findings");
			require(
				summarized.error().Detail.find(blobName) == std::string::npos
					&& summarized.error().Detail.find("bpr-canary") == std::string::npos,
				"the connectivity summary repeats no object name, path or unrecognised text");
			// The bound is the standard-output limit: 18 lines of 54 bytes and a
			// 52-byte line fill 1024, and one byte more is refused without text.
			auto atLimit = std::string{ };
			for (auto line = 0U; line != 18U; ++line) {
				atLimit += "missing blob " + std::string(40U, 'c') + "\n";
			}
			atLimit += std::string(1024U - atLimit.size() - 1U, 'x') + "\n";
			write_text(root.Path / "fsck-output", atLimit);
			const auto bounded = verify();
			require(
				!bounded.has_value()
					&& bounded.error() == application::git_process_failure::nonzero_exit
					&& bounded.error().Detail == "fsck reported 18 missing blobs, 1 other line",
				"the connectivity summary counts retained output up to the standard-output limit");
			write_text(root.Path / "fsck-output", atLimit + "x");
			const auto overLimit = verify();
			require(
				!overLimit.has_value()
					&& overLimit.error() == application::git_process_failure::standard_output_limit
					&& overLimit.error().Detail.empty(),
				"fsck output past the standard-output limit is refused without text");
			std::filesystem::remove(root.Path / "fsck-output");
			require(verify().has_value(), "an empty fsck report still verifies");
		}
	}

	// [[BPR-0880]] The committed fixture packs and what real Git does with
	// them. `tests/fixtures/git/fsck-severity/v1/README.md` records how they
	// are rebuilt; `tests/scripts/fsck_severity_fixture.py` rebuilds them and
	// proves the installed Git knows every message identifier this adapter
	// ships.
	// Files in one pack directory carrying index-pack's temporary name.
	[[nodiscard]] auto index_pack_residue(
		const std::filesystem::path& aPackDirectory) -> std::size_t
	{
		std::error_code error;
		std::size_t     residue = 0U;
		for (
			const auto& entry :
			std::filesystem::directory_iterator{ aPackDirectory, error }) {
			if (entry.path().filename().string().starts_with("tmp_pack_")) {
				++residue;
			}
		}
		return residue;
	}

	auto run_sparse_special_blob_contract() -> void
	{
		temporary_root root{ "git-sparse-special-blobs" };
		auto           adapter      = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, root.Path);
		const auto     installation = adapter->installation();
		if (installation.VersionMajor < 2U || (installation.VersionMajor == 2U && installation.VersionMinor < 44U)) {
			return; // Older Git cannot configure sparse fsck severities.
		}
		const auto source = repository_path(root.Path, '1');
		initialize_repository(*adapter, source, application::git_hash_algorithm::sha1);
		std::uint8_t operation = 0x80U;
		char         digit     = '2';
		struct special_blob_case
		{
			std::string Name;
			std::string Content;
			std::string ExpectedError; // Empty means the blob is deliberately absent.
		};
		const std::array<special_blob_case, 4U> cases{ {
			{ ".gitattributes", "*.cpp text\n", "" },
			{ ".gitmodules", "", "" },
			{ ".gitattributes", std::string(4096U, 'a') + " text\n", "gitattributesLineLength" },
			{ ".gitmodules", "[submodule \"bad\"]\npath = -unsafe\n", "gitmodulesPath" },
		} };
		for (const auto& testCase : cases) {
			const auto malformed = !testCase.ExpectedError.empty();
			const auto blob      = run_fixture_git(source, { "hash-object", "-w", "--stdin" }, testCase.Content);
			const auto tree      = run_fixture_git(source, { "mktree" }, "100644 blob " + blob + "\t" + testCase.Name + "\n");
			const auto prefix    = root.Path / ("special-" + std::to_string(operation));
			const auto packHex   = run_fixture_git(source, { "pack-objects", prefix.string() }, tree + "\n" + (malformed ? blob + "\n" : ""));
			const auto bytes     = read_text(prefix.string() + "-" + packHex + ".pack");
			for (const auto sparse : { false, true }) {
				const auto repository = repository_path(root.Path, digit++);
				initialize_repository(*adapter, repository, application::git_hash_algorithm::sha1);
				const auto identity = make_operation(operation++);
				write_spool(*adapter, identity, std::as_bytes(std::span{ bytes }));
				const application::git_index_pack_request request{
					.Repository        = repository,
					.Operation         = identity,
					.SpoolBytes        = bytes.size(),
					.MaximumInputBytes = bytes.size(),
					.ExpectedPack      = object<application::git_pack_id>(packHex, application::git_hash_algorithm::sha1),
				};
				const auto result = sparse ? adapter->index_sparse_pack(request, { }) : adapter->index_pack(request, { });
				if (sparse && !malformed) {
					require(result.has_value(), "sparse import accepts intentionally absent special blobs without extra stdout");
				} else {
					require(!result, "complete imports refuse absent special blobs and both paths refuse malformed present blobs");
					if (malformed) {
						require(result.error() == application::git_process_failure::unsupported_object
									&& result.error().Detail == testCase.ExpectedError,
								"sparse import retains the exact present-object fsck error");
					}
				}
			}
		}
	}

	/// [[BPR-1873]]. A sparse review's cache holds the head's commit and
	/// trees and no blob or parent, as the gh transport's sparse acquisition
	/// installs them. Copying a workspace out of it packed the head's closure
	/// and stopped at the first missing parent. The workspace instead borrows
	/// the linked clone and indexes a delta pack of what the clone lacks: it
	/// holds every file at the head, its history goes on into the clone, it is
	/// never shallow, and the clone is not written.
	auto run_sparse_agent_workspace_contract() -> void
	{
		temporary_root root{ "git-sparse-agent-workspace" };
		auto           adapter      = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, root.Path);
		const auto     installation = adapter->installation();
		if (installation.VersionMajor < 2U || (installation.VersionMajor == 2U && installation.VersionMinor < 44U)) {
			return; // Older Git cannot configure sparse fsck severities.
		}
		const auto source = repository_path(root.Path, '1');
		initialize_repository(*adapter, source, application::git_hash_algorithm::sha1);
		const auto oldReadme  = run_fixture_git(source, { "hash-object", "-w", "--stdin" }, "the parent's readme\n");
		const auto parentTree = run_fixture_git(source, { "mktree" }, "100644 blob " + oldReadme + "\tREADME.md\n");
		const auto readme     = run_fixture_git(source, { "hash-object", "-w", "--stdin" }, "the head's readme\n");
		const auto code       = run_fixture_git(source, { "hash-object", "-w", "--stdin" }, "int main() { return 0; }\n");
		const auto nested     = run_fixture_git(source, { "mktree" }, "100644 blob " + code + "\tmain.cpp\n");
		const auto tree       = run_fixture_git(source, { "mktree" }, "100644 blob " + readme + "\tREADME.md\n040000 tree " + nested + "\tsrc\n");
		const auto parent     = run_fixture_git(source, { "commit-tree", parentTree }, "parent the review never fetched\n");
		const auto head       = run_fixture_git(source, { "commit-tree", tree, "-p", parent }, "head\n");

		// The sparse cache: the head's commit and trees, as the review holds them.
		const auto cache       = repository_path(root.Path, '2');
		const auto sparsePack  = root.Path / "sparse";
		const auto sparseHex   = run_fixture_git(source, { "pack-objects", sparsePack.string() }, head + "\n" + tree + "\n" + nested + "\n");
		const auto sparseBytes = read_text(sparsePack.string() + "-" + sparseHex + ".pack");
		initialize_repository(*adapter, cache, application::git_hash_algorithm::sha1);
		const auto operation = make_operation(0x91U);
		write_spool(*adapter, operation, std::as_bytes(std::span{ sparseBytes }));
		const auto imported = adapter->index_sparse_pack(
			{
				.Repository        = cache,
				.Operation         = operation,
				.SpoolBytes        = sparseBytes.size(),
				.MaximumInputBytes = sparseBytes.size(),
				.ExpectedPack      = object<application::git_pack_id>(sparseHex, application::git_hash_algorithm::sha1),
			},
			{ });
		require(imported.has_value(), "the sparse cache holds the head's commit and trees");
		const auto inspect = [&](const std::filesystem::path& aRepository, const std::string& aOid) {
			return adapter->inspect_commit({ .Repository = aRepository, .Commit = object<application::git_commit_id>(aOid, application::git_hash_algorithm::sha1) }, { });
		};
		const auto sparseHead = inspect(cache, head);
		const auto fullHead   = inspect(source, head);
		const auto fullRoot   = inspect(source, parent);
		require(sparseHead && !sparseHead->HasFirstParent && fullHead && fullHead->HasFirstParent && fullRoot && !fullRoot->HasFirstParent,
				"the cache reports an actual first parent when resident; a complete root has none");

		// The linked clone holds the parent and lacks the head.
		const auto clone = root.Path / "clone";
		std::filesystem::create_directories(clone);
		static_cast<void>(run_fixture_git(clone / ".git", { "init", "--quiet" }, { }, false));
		static_cast<void>(run_fixture_git(source, { "pack-objects", "--revs", (clone / ".git" / "objects" / "pack" / "pack").string() }, parent + "\n"));
		const auto cloneFiles = [&clone] {
			auto files = std::map<std::string, std::string>{ };
			for (const auto& entry : std::filesystem::recursive_directory_iterator{ clone }) {
				if (entry.is_regular_file()) {
					files.emplace(entry.path().generic_string(), read_text(entry.path()));
				}
			}
			return files;
		};
		const auto cloneBefore = cloneFiles();

		// The delta: what the clone lacks of the head, and nothing it holds.
		const auto deltaDirectory = root.Path / "delta";
		std::filesystem::create_directory(deltaDirectory);
		std::filesystem::permissions(deltaDirectory, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
		const auto deltaHex  = run_fixture_git(source, { "pack-objects", "--revs", (deltaDirectory / "delta").string() }, head + "\n^" + parent + "\n");
		const auto deltaPack = deltaDirectory / ("delta-" + deltaHex + ".pack");
		std::filesystem::remove(deltaDirectory / ("delta-" + deltaHex + ".idx"));
		std::filesystem::permissions(deltaPack, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write,
									 std::filesystem::perm_options::replace);

		temporary_root workspaceParent{ "git-sparse-agent-workspace-parent" };
		const auto     headOid   = core::git_commit_oid{ core::git_hash_algorithm::sha1,
														 object<application::git_commit_id>(head, application::git_hash_algorithm::sha1).Digest };
		const auto     authority = workspace_authority();
		const auto     request   = [&](const std::uint64_t aSession, std::optional<application::git_workspace_delta_pack> aDelta, const bool aBorrow = true) {
			auto made = application::git_agent_workspace_request{
				.Repository      = cache,
				.Materialization = {
					.ApplicationSession = core::application_session_id{ 1U },
					.Authority          = authority,
					.Session            = {
						.Id      = core::agent_session_id{ aSession },
						.Profile = core::external_terminal_profile_id,
						.Binding = {
							.Host        = authority.Host,
							.Repository  = authority.Repository,
							.PullRequest = authority.PullRequest,
							.BaseOid     = headOid,
							.HeadOid     = headOid,
							.LeftEpoch   = core::epoch_ordinal{ 1U },
							.RightEpoch  = core::epoch_ordinal{ 1U },
						},
					},
					.ParentDirectory = workspaceParent.Path,
				},
				.Source = { .Delta = std::move(aDelta), .PullRequestFiles = std::nullopt },
			};
			if (aBorrow) {
				made.Materialization.HistoryClone = clone;
			}
			return made;
		};

		// [[BPR-2295]]. Copying out of a sparse cache never walks past the
		// head: the walk's failure ends history there, and the head's files
		// the cache lacks then refuse the copy, said as the cache copy whose
		// history ended at the head. Git's traverse error no longer ends it.
		auto copyRequest         = request(1U, std::nullopt, false);
		copyRequest.Source.Trace = std::make_shared<core::workspace_trace>();
		const auto copied        = adapter->materialize_agent_workspace(copyRequest, { });
		require(!copied.has_value() && copied.error().Detail.find("traverse parents") == std::string::npos,
				"a copy out of a sparse cache never stops on the head's missing parent");
		require(copyRequest.Source.Trace->Source == core::workspace_source::cache_copy_shallow && copyRequest.Source.Trace->Command == core::workspace_git_command::rev_list
					&& copyRequest.Source.Trace->GitError == core::workspace_git_error::missing_object && !copyRequest.Source.Trace->CloneHeldHead,
				"the shallow connectivity check refuses the missing blobs before pack-objects runs");
		require(std::filesystem::is_empty(workspaceParent.Path), "the refused copy leaves no workspace behind");

		// [[BPR-2295]]. A cache that holds the head's files but not its
		// parent: the copy ends its history at the head and succeeds.
		{
			const auto headOnly  = repository_path(root.Path, '3');
			const auto fullPack  = root.Path / "headfiles";
			const auto fullHex   = run_fixture_git(source, { "pack-objects", fullPack.string() }, head + "\n" + tree + "\n" + nested + "\n" + readme + "\n" + code + "\n");
			const auto fullBytes = read_text(fullPack.string() + "-" + fullHex + ".pack");
			initialize_repository(*adapter, headOnly, application::git_hash_algorithm::sha1);
			const auto headOperation = make_operation(0x92U);
			write_spool(*adapter, headOperation, std::as_bytes(std::span{ fullBytes }));
			require(adapter
						->index_sparse_pack({ .Repository = headOnly, .Operation = headOperation, .SpoolBytes = fullBytes.size(), .MaximumInputBytes = fullBytes.size(), .ExpectedPack = object<application::git_pack_id>(fullHex, application::git_hash_algorithm::sha1) },
											{ })
						.has_value(),
					"the second cache holds the head's commit, trees and files, and not its parent");
			auto shallowRequest         = request(11U, std::nullopt, false);
			shallowRequest.Repository   = headOnly;
			shallowRequest.Source.Trace = std::make_shared<core::workspace_trace>();
			const auto ended            = adapter->materialize_agent_workspace(shallowRequest, { });
			require(ended.has_value() && ended->Workspace.Shallow, "the copy ends its history at the head instead of failing on the missing parent");
			require(shallowRequest.Source.Trace->Source == core::workspace_source::cache_copy_shallow && shallowRequest.Source.Trace->Command == core::workspace_git_command::none,
					"and its trace says so, with no failed command");
			const auto endedPath = std::filesystem::path{ ended->Workspace.Path };
			require(read_text(endedPath / ".git" / "shallow") == head + "\n" && read_text(endedPath / "README.md") == "the head's readme\n"
						&& run_fixture_git(endedPath / ".git", { "rev-list", "--count", "HEAD" }) == "1",
					"its history is the head alone, with every file of it");
			require(adapter->cleanup_agent_workspace(*ended, { }).has_value(), "and it cleans up");
		}

		const auto delta = application::git_workspace_delta_pack{
			.Pack  = deltaPack,
			.Bytes = std::filesystem::file_size(deltaPack),
			.Head  = headOid,
		};
		require(!adapter->materialize_agent_workspace(request(2U, delta, false), { }).has_value(), "a delta with no linked clone to borrow is refused");
		auto other = delta;
		other.Head = core::git_commit_oid{ core::git_hash_algorithm::sha1, object<application::git_commit_id>(parent, application::git_hash_algorithm::sha1).Digest };
		require(!adapter->materialize_agent_workspace(request(3U, other), { }).has_value(), "a delta for another commit is refused");
		auto misstated = delta;
		misstated.Bytes += 1U;
		require(!adapter->materialize_agent_workspace(request(4U, misstated), { }).has_value(), "a delta whose size is misstated is refused");
		require(std::filesystem::is_empty(workspaceParent.Path), "the refused deltas leave no workspace behind");

		auto deltaRequest         = request(5U, delta);
		deltaRequest.Source.Trace = std::make_shared<core::workspace_trace>();
		const auto made           = adapter->materialize_agent_workspace(deltaRequest, { });
		require(made.has_value(), "a sparse review's workspace is made from the linked clone and the delta");
		require(deltaRequest.Source.Trace->Source == core::workspace_source::delta && !deltaRequest.Source.Trace->CloneHeldHead, "[[BPR-2295]] its trace names the delta");
		const auto workspace = std::filesystem::path{ made->Workspace.Path };
		require(read_text(workspace / "README.md") == "the head's readme\n" && read_text(workspace / "src" / "main.cpp") == "int main() { return 0; }\n",
				"the workspace holds every file at the head");
		require(made->Workspace.BorrowsHistory && !made->Workspace.Shallow && !std::filesystem::exists(workspace / ".git" / "shallow"),
				"it borrows the clone's history and is never shallow");
		require(run_fixture_git(workspace / ".git", { "rev-list", "--count", "HEAD" }) == "2", "history goes past the head into the clone");
		require(run_fixture_git(workspace / ".git", { "cat-file", "-p", parent + ":README.md" }) == "the parent's readme",
				"the parent's files are read through the clone");
		require(cloneFiles() == cloneBefore, "the linked clone's files are byte-identical before and after");
		require(adapter->cleanup_agent_workspace(*made, { }).has_value() && !std::filesystem::exists(workspace), "the workspace cleans up normally");
		require(cloneFiles() == cloneBefore, "and cleaning it up leaves the clone untouched");

		// [[BPR-1873]]. No clone: the workspace holds only the pull request's
		// files, from the cache's commit and trees and the bytes the host read.
		const auto codeBytes = std::string{ "int main() { return 0; }\n" };
		auto       prFile    = application::git_workspace_file{ };
		prFile.Path          = "src/main.cpp";
		prFile.Mode          = 0100644U;
		prFile.Blob          = core::git_blob_oid{ core::git_hash_algorithm::sha1, object<application::git_blob_id>(code, application::git_hash_algorithm::sha1).Digest };
		prFile.Bytes         = std::vector<std::uint8_t>{ codeBytes.begin(), codeBytes.end() };
		const auto prOnly    = [&](const std::uint64_t aSession, std::vector<application::git_workspace_file> aFiles, const bool aBorrow = false) {
			auto asked                    = request(aSession, std::nullopt, aBorrow);
			asked.Source.PullRequestFiles = std::move(aFiles);
			return asked;
		};
		auto wrongBytes = prFile;
		wrongBytes.Bytes.push_back('x');
		require(!adapter->materialize_agent_workspace(prOnly(6U, { wrongBytes }), { }).has_value(), "a file whose bytes are not its blob is refused");
		require(!adapter->materialize_agent_workspace(prOnly(7U, { prFile }, true), { }).has_value(), "pull request files with a clone to borrow are refused");
		require(std::filesystem::is_empty(workspaceParent.Path), "the refused pull-request-only workspaces leave nothing behind");
		const auto pullRequestOnly = adapter->materialize_agent_workspace(prOnly(8U, { prFile }), { });
		require(pullRequestOnly.has_value(), "a sparse review with no clone gets a workspace of the pull request's files");
		const auto onlyPath = std::filesystem::path{ pullRequestOnly->Workspace.Path };
		require(read_text(onlyPath / "src" / "main.cpp") == codeBytes && !std::filesystem::exists(onlyPath / "README.md"),
				"AC5: it holds exactly the pull request's files at the head");
		require(pullRequestOnly->Workspace.Shallow && !pullRequestOnly->Workspace.BorrowsHistory && read_text(onlyPath / ".git" / "shallow") == head + "\n",
				"it is shallow at the head and borrows nothing, so the brief says it holds the pull request's files only");
		require(run_fixture_git(onlyPath / ".git", { "rev-parse", "HEAD" }) == head && run_fixture_git(onlyPath / ".git", { "status", "--porcelain" }, { }, false).empty(),
				"its HEAD is the head and git status is clean, though the rest of the head is absent");
		require(adapter->cleanup_agent_workspace(*pullRequestOnly, { }).has_value() && !std::filesystem::exists(onlyPath), "and it cleans up");
	}

	/// [[BPR-1751]], RFC-BPR-0092 Q7. A workspace that borrows a linked
	/// clone's history: one alternates line naming the clone's objects, only
	/// what the clone lacks copied from the cache, nothing written to the clone,
	/// no remote, and a clone that is not a repository refused.
	struct inventory_entry
	{
		std::filesystem::file_type Type;
		std::uintmax_t             Bytes;
		std::int64_t               Written;
		auto                       operator==(const inventory_entry&) const -> bool = default;
	};
	using inventory_snapshot = std::map<std::string, inventory_entry>;
	enum class inventory_reader { cached_entry,
								  current_handle };

	[[nodiscard]] auto current_inventory_entry(const std::filesystem::path& aPath, const std::filesystem::file_type aType, std::error_code& aError) -> inventory_entry
	{
		auto result = inventory_entry{ aType, 0U, 0 };
#if defined(_WIN32)
		const auto handle = ::CreateFileW(aPath.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
										  nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
		if (handle == INVALID_HANDLE_VALUE) {
			aError = std::error_code{ static_cast<int>(::GetLastError()), std::system_category() };
			return result;
		}
		auto       basic    = FILE_BASIC_INFO{ };
		auto       standard = FILE_STANDARD_INFO{ };
		const auto read     = ::GetFileInformationByHandleEx(handle, FileBasicInfo, &basic, static_cast<DWORD>(sizeof(basic)))
			&& ::GetFileInformationByHandleEx(handle, FileStandardInfo, &standard, static_cast<DWORD>(sizeof(standard)));
		const auto failure = read ? ERROR_SUCCESS : ::GetLastError();
		const auto closed  = ::CloseHandle(handle);
		if (!read) {
			aError = std::error_code{ static_cast<int>(failure), std::system_category() };
		} else if (!closed) {
			aError = std::error_code{ static_cast<int>(::GetLastError()), std::system_category() };
		} else if (standard.EndOfFile.QuadPart < 0) {
			aError = std::make_error_code(std::errc::invalid_argument);
		} else {
			aError.clear();
			result.Written = basic.LastWriteTime.QuadPart;
			result.Bytes   = aType == std::filesystem::file_type::regular ? static_cast<std::uintmax_t>(standard.EndOfFile.QuadPart) : 0U;
		}
#else
		result.Written = static_cast<std::int64_t>(std::filesystem::last_write_time(aPath, aError).time_since_epoch().count());
		if (!aError && aType == std::filesystem::file_type::regular) {
			result.Bytes = std::filesystem::file_size(aPath, aError);
		}
#endif
		return result;
	}

	// R165 proves cached enumeration timestamps can change with no Git work.
	// The strict no-write oracle reads current metadata; the control keeps its
	// explicit cached observations to preserve that counterexample.
	[[nodiscard]] auto file_inventory(const std::filesystem::path& aRoot, const inventory_reader aReader = inventory_reader::current_handle) -> inventory_snapshot
	{
		auto seen  = inventory_snapshot{ };
		auto error = std::error_code{ };
		auto path  = aRoot;
		for (auto entry = std::filesystem::recursive_directory_iterator{ aRoot, error }; !error && entry != std::filesystem::recursive_directory_iterator{ }; entry.increment(error)) {
			path                   = entry->path();
			const auto type        = std::filesystem::symlink_status(path, error).type();
			auto       observation = inventory_entry{ type, 0U, 0 };
			if (!error && aReader == inventory_reader::current_handle) {
				observation = current_inventory_entry(path, type, error);
			} else if (!error) {
				if (entry->is_regular_file(error) && !error) {
					observation.Bytes = entry->file_size(error);
				}
				if (!error) {
					observation.Written = static_cast<std::int64_t>(entry->last_write_time(error).time_since_epoch().count());
				}
			}
			if (error) {
				break;
			}
			seen.emplace(path.string(), observation);
		}
		if (error) {
			std::cerr << "GIT_CLONE_INVENTORY_ERROR path=" << path.string() << " error=" << error.value() << '\n';
		}
		require(!error, "the reviewer-clone inventory reads every fixture entry");
		return seen;
	}

	void report_inventory_changes(const inventory_snapshot& aBefore, const inventory_snapshot& aAfter, const std::string_view aStage)
	{
		if (aBefore == aAfter) {
			return;
		}
		std::cerr << "GIT_CLONE_INVENTORY stage=" << aStage << " before=" << aBefore.size() << " after=" << aAfter.size() << '\n';
		auto remaining = 8U;
		for (const auto& [path, old] : aBefore) {
			const auto current = aAfter.find(path);
			if (remaining != 0U && (current == aAfter.end() || current->second != old)) {
				std::cerr << "GIT_CLONE_CHANGED path=" << path << " present=" << (current != aAfter.end())
						  << " before-type=" << static_cast<int>(old.Type) << " before-size=" << old.Bytes << " before-ticks=" << old.Written;
				if (current != aAfter.end()) {
					std::cerr << " after-type=" << static_cast<int>(current->second.Type) << " after-size=" << current->second.Bytes << " after-ticks=" << current->second.Written;
				}
				std::cerr << '\n';
				--remaining;
			}
		}
		for (const auto& [path, entry] : aAfter) {
			if (remaining != 0U && !aBefore.contains(path)) {
				std::cerr << "GIT_CLONE_ADDED path=" << path << " type=" << static_cast<int>(entry.Type) << " size=" << entry.Bytes << " ticks=" << entry.Written << '\n';
				--remaining;
			}
		}
	}

	/// The objects in a repository's own packs, from `count-objects -v`,
	/// which counts no alternate.
	[[nodiscard]] auto in_pack(const std::filesystem::path& aGitDirectory) -> std::string
	{
		QProcess process;
		process.setProgram(QString::fromStdString(BPR_TEST_GIT_EXECUTABLE));
		process.setArguments({ QString::fromStdString("--git-dir=" + aGitDirectory.string()), QStringLiteral("count-objects"), QStringLiteral("-v") });
		auto environment = QProcessEnvironment::systemEnvironment();
		environment.insert("GIT_CONFIG_NOSYSTEM", "1");
		environment.insert("LC_ALL", "C");
		process.setProcessEnvironment(environment);
		process.start();
		require(process.waitForStarted(5000) && process.waitForFinished(10000) && process.exitCode() == 0, "count-objects runs");
		const auto counted = process.readAllStandardOutput().toStdString();
		const auto at      = counted.find("in-pack: ");
		return at == std::string::npos ? std::string{ } : counted.substr(at + 9U, counted.find('\n', at) - at - 9U);
	}

#ifdef BPR_AGENT_SUPERVISOR_EXECUTABLE
	/// [[BPR-2246]]. A native session's workspace borrows a linked clone that
	/// holds the head but not all of its history. The owner's 0.5.0 report:
	/// "fatal: Failed to traverse parents of commit <head>" and no copy. A
	/// shallow clone's history ends where the clone's does; a clone that has
	/// simply lost an ancestor lends the head and base it holds. Either way the
	/// copy is made, keeps no borrowed store, and resumes.
	auto run_incomplete_clone_history_workspace_contract() -> void
	{
		temporary_root root{ "git-incomplete-clone-history" };
		const auto     cacheIsolation = root.Path / "cache";
		require(std::filesystem::create_directory(cacheIsolation), "create the cache isolation");
		std::filesystem::permissions(cacheIsolation, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
		const auto registry = root.Path / "registry";
		auto       adapter  = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
		// The review's cache: base, then mid, then head, each with its own file.
		const auto cache = repository_path(cacheIsolation, '1');
		initialize_repository(*adapter, cache, application::git_hash_algorithm::sha1);
		const auto commit = [&](const std::string& aText, const std::optional<std::string>& aParent) {
			const auto blob = run_fixture_git(cache, { "hash-object", "-w", "--stdin" }, aText + "\n");
			const auto tree = run_fixture_git(cache, { "mktree" }, "100644 blob " + blob + "\tREADME.md\n");
			auto       made = std::vector<std::string>{ "commit-tree", tree };
			if (aParent) {
				made.insert(made.end(), { "-p", *aParent });
			}
			return std::array{ run_fixture_git(cache, made, aText + "\n"), tree, blob };
		};
		const auto base = commit("base", std::nullopt);
		const auto mid  = commit("mid", base[0]);
		const auto head = commit("head", mid[0]);
		const auto oid  = [](const std::string& aHex) {
			return core::git_commit_oid{ core::git_hash_algorithm::sha1, object<application::git_commit_id>(aHex, application::git_hash_algorithm::sha1).Digest };
		};
		const auto authority = workspace_authority();
		auto       session   = std::uint64_t{ 20U };
		// A clone whose .git holds exactly `aObjects`, with `aShallow` as its
		// shallow list when there is one.
		const auto clone = [&](const std::string& aName, const std::string& aObjects, const std::optional<std::string>& aShallow) {
			const auto path = root.Path / aName;
			std::filesystem::create_directories(path);
			static_cast<void>(run_fixture_git(path / ".git", { "init", "--quiet" }, { }, false));
			static_cast<void>(run_fixture_git(cache, { "pack-objects", (path / ".git" / "objects" / "pack" / "pack").string() }, aObjects));
			if (aShallow) {
				write_text(path / ".git" / "shallow", *aShallow);
			}
			return path;
		};
		const auto materialize = [&](const std::filesystem::path& aClone) {
			const auto parent = root.Path / ("neighbourhood-" + std::to_string(session));
			std::filesystem::create_directory(parent);
			std::filesystem::permissions(parent, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
			auto made                                        = application::git_agent_workspace_request{ };
			made.Repository                                  = cache;
			made.Materialization.ApplicationSession          = core::application_session_id{ 1U };
			made.Materialization.Authority                   = authority;
			made.Materialization.Session.Id                  = core::agent_session_id{ session++ };
			made.Materialization.Session.Profile             = core::external_terminal_profile_id;
			made.Materialization.Session.Binding.Host        = authority.Host;
			made.Materialization.Session.Binding.Repository  = authority.Repository;
			made.Materialization.Session.Binding.PullRequest = authority.PullRequest;
			made.Materialization.Session.Binding.BaseOid     = oid(base[0]);
			made.Materialization.Session.Binding.HeadOid     = oid(head[0]);
			made.Materialization.Session.Binding.LeftEpoch   = core::epoch_ordinal{ 1U };
			made.Materialization.Session.Binding.RightEpoch  = core::epoch_ordinal{ 1U };
			made.Materialization.ParentDirectory             = parent;
			made.Materialization.HistoryClone                = aClone;
			made.Materialization.RetainForSession            = true;
			auto owned                                       = adapter->materialize_agent_workspace(made, { });
			if (!owned) {
				std::cerr << "incomplete-clone:failure=" << static_cast<unsigned>(owned.error().Code) << ":detail=" << owned.error().Detail << '\n';
			}
			return owned;
		};
		const auto objects = [](const std::array<std::string, 3U>& aCommit) { return aCommit[0] + "\n" + aCommit[1] + "\n" + aCommit[2] + "\n"; };

		// Shallow at mid: the clone holds head and mid, and says mid's parent
		// was never fetched.
		{
			const auto shallowClone = clone("shallow-clone", objects(head) + objects(mid), mid[0] + "\n");
			const auto owned        = materialize(shallowClone);
			require(owned.has_value() && !owned->Workspace.Shallow, "a retained workspace borrowing a shallow clone is made");
			const auto tree = std::filesystem::path{ owned->Workspace.Path };
			// [[BPR-2289]]. It keeps borrowing the clone's store.
			require(read_text(tree / ".git" / "objects" / "info" / "alternates") == std::filesystem::canonical(shallowClone / ".git" / "objects").string() + "\n", "the copy keeps borrowing the clone's store");
			require(read_text(tree / ".git" / "shallow") == mid[0] + "\n", "the copy's history ends where the clone's does");
			require(run_fixture_git(tree / ".git", { "rev-list", "--count", "HEAD" }) == "2", "the copy walks the history the clone holds");
			require(read_text(tree / "README.md") == "head\n", "the head's files are checked out");
			require(!owned->RequiredBase, "a base the clone did not lend is not required to resume");
			require(adapter->inspect_agent_workspace(*owned, cache, { }).has_value(), "the copy resumes");
		}
		// The owner's case: shallow at the head itself, as `--depth 1` makes.
		{
			const auto shallowClone = clone("depth-one-clone", objects(head), head[0] + "\n");
			const auto owned        = materialize(shallowClone);
			require(owned.has_value(), "a retained workspace borrowing a depth-one clone is made");
			const auto tree = std::filesystem::path{ owned->Workspace.Path };
			require(run_fixture_git(tree / ".git", { "rev-list", "--count", "HEAD" }) == "1", "the depth-one copy holds the head");
		}
		// No shallow list, and mid is gone: Git cannot walk past the head.
		{
			const auto brokenClone = clone("missing-ancestor-clone", objects(head) + objects(base), std::nullopt);
			const auto owned       = materialize(brokenClone);
			require(owned.has_value(), "a retained workspace borrowing a clone that lost an ancestor is still made");
			const auto tree = std::filesystem::path{ owned->Workspace.Path };
			require(std::filesystem::exists(tree / ".git" / "objects" / "info" / "alternates"), "the repaired copy keeps borrowing the clone's store");
			require(read_text(tree / ".git" / "shallow") == head[0] + "\n" + base[0] + "\n", "the repaired copy's history ends at the head and the base");
			require(run_fixture_git(tree / ".git", { "cat-file", "-t", base[0] }) == "commit", "the base the clone held is kept");
			require(owned->RequiredBase == std::optional{ oid(base[0]) }, "a base the copy holds is required to resume");
			require(adapter->inspect_agent_workspace(*owned, cache, { }).has_value(), "the repaired copy resumes");
		}
	}

	/// [[BPR-2294]]. A retained workspace on a head of 20,000 files, with a
	/// linked clone one commit behind it: the clone's folders are its cache,
	/// so only the files that differ are written; the clone's dirty and
	/// untracked files do not reach it, nothing in the clone changes, edits stay
	/// in the workspace, and it resumes after the clone's gc.
	/// [[BPR-2294]]. Git in a fixture working tree, given \p aInput on its
	/// standard input, with a bound a 20,000-file index refresh fits under a
	/// busy machine; its output, trimmed.
	[[nodiscard]] auto run_clone_git_with_input(const std::filesystem::path& aGitDirectory, const std::vector<std::string>& aArguments, const std::string& aInput) -> std::string
	{
		QProcess process;
		process.setProgram(QString::fromStdString(BPR_TEST_GIT_EXECUTABLE));
		auto command = QStringList{ QString::fromStdString("--git-dir=" + aGitDirectory.string()), QString::fromStdString("--work-tree=" + aGitDirectory.parent_path().string()) };
		for (const auto& argument : aArguments) {
			command.push_back(QString::fromStdString(argument));
		}
		process.setArguments(command);
		auto environment = QProcessEnvironment::systemEnvironment();
		environment.insert("GIT_CONFIG_NOSYSTEM", "1");
		environment.insert("GIT_CONFIG_GLOBAL", QString::fromStdString((aGitDirectory.parent_path().parent_path() / "fixture-global-config").string()));
		environment.insert("GIT_AUTHOR_NAME", "BetterPullReview Fixture");
		environment.insert("GIT_AUTHOR_EMAIL", "fixture@betterpullreview.invalid");
		environment.insert("GIT_AUTHOR_DATE", "2000-01-01T00:00:00+0000");
		environment.insert("GIT_COMMITTER_NAME", "BetterPullReview Fixture");
		environment.insert("GIT_COMMITTER_EMAIL", "fixture@betterpullreview.invalid");
		environment.insert("GIT_COMMITTER_DATE", "2000-01-01T00:00:00+0000");
		process.setProcessEnvironment(environment);
		process.setWorkingDirectory(QString::fromStdString(aGitDirectory.parent_path().string()));
		process.start();
		require(process.waitForStarted(5000), "the clone fixture's Git starts");
		if (!aInput.empty()) {
			require(process.write(aInput.data(), static_cast<qint64>(aInput.size())) == static_cast<qint64>(aInput.size()), "the clone fixture's Git input is queued");
		}
		process.closeWriteChannel();
		require(process.waitForFinished(120000) && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0, "the clone fixture's Git succeeds");
		return process.readAllStandardOutput().trimmed().toStdString();
	}

	/// [[BPR-2294]]. Git in a fixture working tree; its output, trimmed.
	[[nodiscard]] auto run_clone_git(const std::filesystem::path& aGitDirectory, const std::vector<std::string>& aArguments) -> std::string
	{
		return run_clone_git_with_input(aGitDirectory, aArguments, { });
	}

	/// [[BPR-2525]]. A `git fast-import` stream's `data` command for \p aText.
	[[nodiscard]] auto fast_import_data(const std::string& aText) -> std::string
	{
		return "data " + std::to_string(aText.size()) + "\n" + aText + "\n";
	}

	/// [[BPR-2525]]. A `git fast-import` stream's `M` command writing
	/// \p aText at \p aPath.
	[[nodiscard]] auto fast_import_file(const std::string& aPath, const std::string& aText) -> std::string
	{
		return "M 100644 inline " + aPath + "\n" + fast_import_data(aText);
	}

	#if defined(Q_OS_MACOS)
	/// [[BPR-2321]]. The linked clone of \ref run_linked_clone_checkout_contract
	/// with an ignored folder of many small files inside a tracked folder, then
	/// with untracked files scattered across many folders. The ignored files are
	/// never cloned and `clean` removes none; the workspace is ready in about
	/// the time the clone with none took. Scattered past the seed's bound, every
	/// file is checked out, and the trace says so.
	///
	/// \details `BPR_TEST_SEED_IGNORED_FILES` sets the ignored file count
	/// (100,000 by default; the files are empty).
	template <typename TMaterialize, typename TCheck, typename TWritten>
	void run_linked_clone_ignored_content(const std::filesystem::path& aClone, TMaterialize& aMaterialize, const core::workspace_seed_trace& aSeed,
										  const TCheck& aCheck, const TWritten& aWritten, const std::chrono::milliseconds aBaseline)
	{
		auto ignoredFiles = std::size_t{ 100000U };
		#if defined(_MSC_VER)
			#pragma warning(push)
			#pragma warning(disable : 4996)
		#endif
		const auto* const configured = std::getenv("BPR_TEST_SEED_IGNORED_FILES");
		#if defined(_MSC_VER)
			#pragma warning(pop)
		#endif
		if (configured != nullptr && *configured != '\0') {
			ignoredFiles = static_cast<std::size_t>(std::strtoull(configured, nullptr, 10));
		}
		// `build/` is ignored: a vendored dependency tree inside module3.
		const auto ignored = aClone / "module3" / "build" / "dependencies";
		for (std::size_t file = 0U; file < ignoredFiles; ++file) {
			const auto folder = ignored / ("package" + std::to_string(file / 1000U));
			if (file % 1000U == 0U) {
				std::filesystem::create_directories(folder);
			}
			std::ofstream{ folder / ("part" + std::to_string(file % 1000U) + ".h") };
		}
		{
			auto [workspace, elapsed] = aMaterialize();
			const auto tree           = std::filesystem::path{ workspace.Workspace.Path };
			aCheck(tree);
			const auto writes = aWritten(tree);
			std::cout << "LINKED_CLONE_IGNORED:files=20003:ignored=" << ignoredFiles << ":seeded_ms=" << elapsed.count() << ":baseline_ms=" << aBaseline.count() << ":walk_ms=" << aSeed.WalkMilliseconds
					  << ":clone_ms=" << aSeed.CloneMilliseconds << ":refresh_ms=" << aSeed.RefreshMilliseconds << ":checkout_ms=" << aSeed.CheckoutMilliseconds << ":clean_ms=" << aSeed.CleanMilliseconds
					  << ":folders=" << aSeed.FoldersCloned << ":files=" << aSeed.FilesCloned << ":written=" << aSeed.FilesWritten << ":cleaned=" << aSeed.Cleaned << '\n';
			require(aSeed.Outcome == core::workspace_seed_outcome::seeded, "a clone with ignored content is still a cache");
			require(aSeed.Cleaned == 0U && aSeed.FilesCloned + aSeed.FoldersCloned <= 500U, "none of the ignored files is cloned, and clean removes none");
			require(writes <= 5U, "only the files that differ are written");
		}
		std::filesystem::remove_all(ignored);
		// Untracked files in a few folders: those folders' files are cloned
		// one by one, within the bound.
		const auto scatter = [&](const int aFolders) {
			for (int folder = 10; folder < 10 + aFolders; ++folder) {
				write_text(aClone / ("module" + std::to_string(folder)) / "stray.txt", "the reviewer's scratch\n");
			}
		};
		const auto gather = [&](const int aFolders) {
			for (int folder = 10; folder < 10 + aFolders; ++folder) {
				std::filesystem::remove(aClone / ("module" + std::to_string(folder)) / "stray.txt");
			}
		};
		scatter(10);
		{
			auto [workspace, elapsed] = aMaterialize();
			aCheck(std::filesystem::path{ workspace.Workspace.Path });
			require(!std::filesystem::exists(std::filesystem::path{ workspace.Workspace.Path } / "module10" / "stray.txt"), "a stray untracked file is not cloned");
			std::cout << "LINKED_CLONE_SCATTERED:folders=10:ms=" << elapsed.count() << ":outcome=" << static_cast<unsigned>(aSeed.Outcome) << ":files=" << aSeed.FilesCloned << ":cleaned=" << aSeed.Cleaned << '\n';
			require(aSeed.Outcome == core::workspace_seed_outcome::seeded && aSeed.Cleaned == 0U, "a few folders with untracked files still seed");
		}
		gather(10);
		// In 60 of the 100 folders: cloning their files one by one would take
		// more calls than half the head's files, so every file is checked out.
		scatter(60);
		{
			auto [workspace, elapsed] = aMaterialize();
			aCheck(std::filesystem::path{ workspace.Workspace.Path });
			std::cout << "LINKED_CLONE_SCATTERED:folders=60:ms=" << elapsed.count() << ":outcome=" << static_cast<unsigned>(aSeed.Outcome) << ":written=" << aSeed.FilesWritten << ":cleaned=" << aSeed.Cleaned << '\n';
			require(aSeed.Outcome == core::workspace_seed_outcome::too_spread && aSeed.FilesWritten == 20003U && aSeed.Cleaned == 0U, "past the bound the log names the fallback, and every file is checked out");
		}
		gather(60);
	}
	#endif

	auto run_linked_clone_checkout_contract() -> void
	{
		temporary_root root{ "git-linked-clone-checkout" };
		const auto     cacheIsolation = root.Path / "cache";
		require(std::filesystem::create_directory(cacheIsolation), "create the cache isolation");
		std::filesystem::permissions(cacheIsolation, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
		auto       adapter = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, root.Path / "registry");
		const auto cache   = repository_path(cacheIsolation, '1');
		initialize_repository(*adapter, cache, application::git_hash_algorithm::sha1);
		// The reviewer's clone: 20,000 files in 100 folders and a README,
		// checked out at the base.
		const auto clone = root.Path / "clone";
		std::filesystem::create_directories(clone);
		const auto git = clone / ".git";
		static_cast<void>(run_clone_git(git, { "init", "--quiet" }));
		const auto fixtureStarted = std::chrono::steady_clock::now();
		// [[BPR-2525]]. Both commits are written by one `git fast-import` into
		// one pack. A 20,000-file `add` writes a loose object per file, which
		// on Windows ran past the bound. The files on disk are the base's.
		auto       baseFiles = std::string{ };
		const auto put       = [&](const std::filesystem::path& aRelative, const std::string& aText) {
			write_text(clone / aRelative, aText);
			baseFiles += fast_import_file(aRelative.generic_string(), aText);
		};
		for (int folder = 0; folder < 100; ++folder) {
			const auto directory = std::filesystem::path{ "module" + std::to_string(folder) };
			std::filesystem::create_directories(clone / directory);
			for (int file = 0; file < 200; ++file) {
				put(directory / ("source" + std::to_string(file) + ".cpp"), "// module " + std::to_string(folder) + " file " + std::to_string(file) + "\nint value() { return " + std::to_string(file) + "; }\n");
			}
		}
		put("README.md", "base\n");
		put(".gitignore", "build/\n");
		// The pull request's head changes one file and adds one; the clone's
		// branch stays at the base.
		const auto branch    = run_clone_git(git, { "symbolic-ref", "HEAD" });
		const auto committer = std::string{ "committer BetterPullReview Fixture <fixture@betterpullreview.invalid> 946684800 +0000\n" };
		const auto stream    = "commit " + branch + "\nmark :1\n" + committer + fast_import_data("base") + baseFiles + "commit refs/heads/pull-request\nmark :2\n" + committer + fast_import_data("head")
			+ "from :1\n" + fast_import_file("module7/source3.cpp", "// changed by the pull request\n") + fast_import_file("module9/added.cpp", "// added by the pull request\n");
		static_cast<void>(run_clone_git_with_input(git, { "fast-import", "--quiet" }, stream));
		const auto base = run_clone_git(git, { "rev-parse", "HEAD" });
		const auto head = run_clone_git(git, { "rev-parse", "pull-request" });
		// The index is the base's; the refresh below stats and hashes the files.
		static_cast<void>(run_clone_git(git, { "read-tree", base }));
		// Every file of the clone is old; the clone's index is current.
		const auto old = std::filesystem::file_time_type::clock::now() - std::chrono::hours{ 24 * 365 };
		for (const auto& entry : std::filesystem::recursive_directory_iterator{ clone }) {
			if (entry.is_regular_file() && entry.path().string().find("/.git/") == std::string::npos) {
				std::filesystem::last_write_time(entry.path(), old);
			}
		}
		static_cast<void>(run_clone_git(git, { "update-index", "-q", "--refresh" }));
		require(run_clone_git(git, { "status", "--porcelain", "--untracked-files=all" }).empty(), "the clone is its base, clean");
		std::cout << "LINKED_CLONE_FIXTURE:files=20002:ms=" << std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - fixtureStarted).count() << '\n';
		// What the reviewer has in the clone: a dirty tracked file, an
		// untracked one and an ignored build folder.
		write_text(clone / "module1" / "source1.cpp", "// the reviewer's unsaved edit\n");
		write_text(clone / "module2" / "notes.txt", "the reviewer's untracked notes\n");
		std::filesystem::create_directories(clone / "module3" / "build");
		write_text(clone / "module3" / "build" / "output.o", "object\n");
		const auto cloneIndex = read_text(git / "index");

		auto       session = std::uint64_t{ 60U };
		const auto oid     = [](const std::string& aHex) {
			return core::git_commit_oid{ core::git_hash_algorithm::sha1, object<application::git_commit_id>(aHex, application::git_hash_algorithm::sha1).Digest };
		};
		const auto authority = workspace_authority();
		// [[BPR-2321]]. The last materialization's seed, as its log line names it.
		auto       seed        = core::workspace_seed_trace{ };
		const auto materialize = [&]() {
			const auto parent = root.Path / ("neighbourhood-" + std::to_string(session));
			std::filesystem::create_directory(parent);
			std::filesystem::permissions(parent, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
			auto made                                        = application::git_agent_workspace_request{ };
			made.Repository                                  = cache;
			made.Materialization.ApplicationSession          = core::application_session_id{ 1U };
			made.Materialization.Authority                   = authority;
			made.Materialization.Session.Id                  = core::agent_session_id{ session++ };
			made.Materialization.Session.Profile             = core::external_terminal_profile_id;
			made.Materialization.Session.Binding.Host        = authority.Host;
			made.Materialization.Session.Binding.Repository  = authority.Repository;
			made.Materialization.Session.Binding.PullRequest = authority.PullRequest;
			made.Materialization.Session.Binding.BaseOid     = oid(base);
			made.Materialization.Session.Binding.HeadOid     = oid(head);
			made.Materialization.Session.Binding.LeftEpoch   = core::epoch_ordinal{ 1U };
			made.Materialization.Session.Binding.RightEpoch  = core::epoch_ordinal{ 1U };
			made.Materialization.ParentDirectory             = parent;
			made.Materialization.HistoryClone                = clone;
			made.Materialization.RetainForSession            = true;
			made.Source.Trace                                = std::make_shared<core::workspace_trace>();
			const auto started                               = std::chrono::steady_clock::now();
			auto       owned                                 = adapter->materialize_agent_workspace(made, { });
			const auto elapsed                               = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started);
			require(owned.has_value(), "a retained workspace borrowing the clone is made");
			seed = made.Source.Trace->Seed;
			return std::pair{ std::move(*owned), elapsed };
		};
		// The files written, rather than cloned: newer than the clone's.
		const auto written = [&](const std::filesystem::path& aTree) {
			auto count = std::size_t{ 0U };
			for (const auto& entry : std::filesystem::recursive_directory_iterator{ aTree }) {
				if (entry.is_regular_file() && entry.path().string().find("/.git/") == std::string::npos && entry.last_write_time() > old + std::chrono::hours{ 1 }) {
					++count;
				}
			}
			return count;
		};
		const auto check = [&](const std::filesystem::path& aTree) {
			require(read_text(aTree / "module7" / "source3.cpp") == "// changed by the pull request\n" && read_text(aTree / "module9" / "added.cpp") == "// added by the pull request\n",
					"the head's changed and added files are there");
			require(read_text(aTree / "module1" / "source1.cpp") == "// module 1 file 1\nint value() { return 1; }\n", "the clone's unsaved edit is not; the head's file is");
			require(!std::filesystem::exists(aTree / "module2" / "notes.txt") && !std::filesystem::exists(aTree / "module3" / "build"), "the clone's untracked and ignored files are not");
			require(run_clone_git(aTree / ".git", { "status", "--porcelain" }).empty(), "the workspace is the head, clean");
			require(std::filesystem::exists(aTree / "module99" / "source199.cpp") && std::filesystem::exists(aTree / "module0" / "source0.cpp"), "every file of the head is there");
		};

		auto [seeded, seededTime] = materialize();
		const auto seededTrace    = seed;
		const auto tree           = std::filesystem::path{ seeded.Workspace.Path };
		check(tree);
		const auto seededWrites = written(tree);
		// The same head with no index to seed from: every file is checked out.
		std::filesystem::rename(git / "index", root.Path / "clone-index");
		auto [full, fullTime] = materialize();
		std::filesystem::rename(root.Path / "clone-index", git / "index");
		check(std::filesystem::path{ full.Workspace.Path });
		const auto fullWrites = written(std::filesystem::path{ full.Workspace.Path });
		std::cout << "LINKED_CLONE_CHECKOUT:files=20003:seeded_ms=" << seededTime.count() << ":seeded_written=" << seededWrites << ":full_ms=" << fullTime.count() << ":full_written=" << fullWrites << '\n';
	#if defined(Q_OS_MACOS)
		// The changed, the added, the clone's dirty file and the two top-level files.
		require(seededWrites <= 5U, "seeded from the clone, only the files that differ are written");
	#endif
		require(fullWrites >= 20000U, "without the clone's index every file is written");
		require(read_text(git / "index") == cloneIndex && run_clone_git(git, { "rev-parse", "HEAD" }) == base, "nothing in the clone changed");
	#if defined(Q_OS_MACOS)
		// [[BPR-2321]]. The clone's untracked notes and ignored build folder
		// are never cloned: their folders are made and the head's files in them
		// cloned one by one, so `clean` finds nothing.
		require(seededTrace.Outcome == core::workspace_seed_outcome::seeded && seededTrace.Cleaned == 0U && seededTrace.FilesCloned <= 402U && seededTrace.FoldersCloned >= 97U,
				"the seed clones the pure folders whole, the head's files in the others, and cleans nothing");
		run_linked_clone_ignored_content(clone, materialize, seed, check, written, seededTime);
		require(read_text(git / "index") == cloneIndex && run_clone_git(git, { "rev-parse", "HEAD" }) == base, "nothing in the clone changed");
	#else
		static_cast<void>(seededTrace);
	#endif
		// A clone whose index hides a file it lacks (skip-worktree) is no
		// cache: every file is checked out.
		static_cast<void>(run_clone_git(git, { "update-index", "--skip-worktree", "module4/source4.cpp" }));
		std::filesystem::remove(clone / "module4" / "source4.cpp");
		{
			auto [hidden, hiddenTime] = materialize();
			static_cast<void>(hiddenTime);
			check(std::filesystem::path{ hidden.Workspace.Path });
			require(read_text(std::filesystem::path{ hidden.Workspace.Path } / "module4" / "source4.cpp") == "// module 4 file 4\nint value() { return 4; }\n", "a file the clone hides is checked out");
		}
		// The agent's edits stay in the workspace.
		write_text(tree / "module5" / "source5.cpp", "// the agent's edit\n");
		require(read_text(clone / "module5" / "source5.cpp") == "// module 5 file 5\nint value() { return 5; }\n", "an edit in the workspace does not reach the clone");
		// [[BPR-2289]]. It resumes after the clone's gc.
		static_cast<void>(run_clone_git(git, { "gc", "--quiet", "--prune=now" }));
		const auto resumed = adapter->inspect_agent_workspace(seeded, cache, { });
		if (!resumed) {
			std::cerr << "linked-clone-resume:failure=" << static_cast<unsigned>(resumed.error().Code) << ":detail=" << resumed.error().Detail << '\n';
		}
		require(resumed.has_value(), "the workspace resumes after the clone's gc");
		require(read_text(tree / "module5" / "source5.cpp") == "// the agent's edit\n", "the agent's edit is kept");
	}

	#if defined(Q_OS_MACOS)
	/// [[BPR-2345]]. A linked clone whose head holds file names that are not
	/// ASCII (`ø`, and a name with a combining mark) in a tracked folder, one
	/// of them LFS-style: the clone holds its content, the head a pointer of
	/// another size. The seed reads the head's paths unquoted, so the folder
	/// is cloned whole and the workspace is seeded; with the file missing from
	/// the clone it is checked out as its pointer and the index takes that
	/// file's size, so the final check passes; a head path that still begins
	/// with a quote is refused, not failed.
	auto run_linked_clone_unicode_contract() -> void
	{
		temporary_root root{ "git-linked-clone-unicode" };
		const auto     cacheIsolation = root.Path / "cache";
		require(std::filesystem::create_directory(cacheIsolation), "create the cache isolation");
		std::filesystem::permissions(cacheIsolation, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
		auto       adapter = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, root.Path / "registry");
		const auto cache   = repository_path(cacheIsolation, '1');
		initialize_repository(*adapter, cache, application::git_hash_algorithm::sha1);
		const auto clone = root.Path / "clone";
		std::filesystem::create_directories(clone);
		const auto git = clone / ".git";
		static_cast<void>(run_clone_git(git, { "init", "--quiet" }));
		// The clone's LFS: its clean filter stores a pointer for the content,
		// so the clone's index records the content's size for the pointer's
		// blob. Workspace Git clears the filters and writes the pointer.
		const auto pointer = std::string{ "version https://git-lfs.github.com/spec/v1\noid sha256:" } + std::string(64U, 'a') + "\nsize 1870\n";
		const auto content = std::string(1870U, 'L');
		write_text(root.Path / "pointer", pointer);
		static_cast<void>(run_clone_git(git, { "config", "filter.lfs.clean", "cat >/dev/null; cat '" + (root.Path / "pointer").string() + "'" }));
		for (int folder = 0; folder < 10; ++folder) {
			const auto directory = clone / ("module" + std::to_string(folder));
			std::filesystem::create_directories(directory);
			for (int file = 0; file < 20; ++file) {
				write_text(directory / ("source" + std::to_string(file) + ".cpp"), "// module " + std::to_string(folder) + " file " + std::to_string(file) + "\n");
			}
		}
		// `fø.bin` (UTF-8 c3 b8) and `x́.txt` (x and U+0301, which no
		// normalization composes).
		const auto lfsName       = std::string{ "f\xc3\xb8.bin" };
		const auto combiningName = std::string{ "x\xcc\x81.txt" };
		std::filesystem::create_directories(clone / "assets");
		write_text(clone / "assets" / "plain.txt", "plain\n");
		write_text(clone / "assets" / lfsName, content);
		write_text(clone / "assets" / combiningName, "a combining mark\n");
		write_text(clone / ".gitattributes", "*.bin filter=lfs\n");
		static_cast<void>(run_clone_git(git, { "add", "-A" }));
		static_cast<void>(run_clone_git(git, { "commit", "--quiet", "-m", "base" }));
		const auto base = run_clone_git(git, { "rev-parse", "HEAD" });
		require(run_clone_git(git, { "cat-file", "-p", "HEAD:assets/" + lfsName }) + "\n" == pointer, "the head holds the LFS file as its pointer");
		write_text(clone / "module7" / "source3.cpp", "// changed by the pull request\n");
		static_cast<void>(run_clone_git(git, { "add", "-A" }));
		static_cast<void>(run_clone_git(git, { "commit", "--quiet", "-m", "head" }));
		const auto head = run_clone_git(git, { "rev-parse", "HEAD" });
		// Another head adds a top-level file whose name begins with a quote.
		write_text(clone / "\"quoted.txt", "quoted\n");
		static_cast<void>(run_clone_git(git, { "add", "-A" }));
		static_cast<void>(run_clone_git(git, { "commit", "--quiet", "-m", "quoted" }));
		const auto quoted = run_clone_git(git, { "rev-parse", "HEAD" });
		static_cast<void>(run_clone_git(git, { "reset", "--quiet", "--hard", base }));
		require(read_text(clone / "assets" / lfsName) == content, "the clone holds the LFS file's content");
		const auto old = std::filesystem::file_time_type::clock::now() - std::chrono::hours{ 24 * 365 };
		for (const auto& entry : std::filesystem::recursive_directory_iterator{ clone }) {
			if (entry.is_regular_file() && entry.path().string().find("/.git/") == std::string::npos) {
				std::filesystem::last_write_time(entry.path(), old);
			}
		}
		static_cast<void>(run_clone_git(git, { "update-index", "-q", "--refresh" }));
		const auto cloneIndex = read_text(git / "index");

		auto       session = std::uint64_t{ 90U };
		const auto oid     = [](const std::string& aHex) {
			return core::git_commit_oid{ core::git_hash_algorithm::sha1, object<application::git_commit_id>(aHex, application::git_hash_algorithm::sha1).Digest };
		};
		const auto authority   = workspace_authority();
		auto       seed        = core::workspace_seed_trace{ };
		const auto materialize = [&](const std::string& aHead) {
			const auto parent = root.Path / ("neighbourhood-" + std::to_string(session));
			std::filesystem::create_directory(parent);
			std::filesystem::permissions(parent, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
			auto made                                        = application::git_agent_workspace_request{ };
			made.Repository                                  = cache;
			made.Materialization.ApplicationSession          = core::application_session_id{ 1U };
			made.Materialization.Authority                   = authority;
			made.Materialization.Session.Id                  = core::agent_session_id{ session++ };
			made.Materialization.Session.Profile             = core::external_terminal_profile_id;
			made.Materialization.Session.Binding.Host        = authority.Host;
			made.Materialization.Session.Binding.Repository  = authority.Repository;
			made.Materialization.Session.Binding.PullRequest = authority.PullRequest;
			made.Materialization.Session.Binding.BaseOid     = oid(base);
			made.Materialization.Session.Binding.HeadOid     = oid(aHead);
			made.Materialization.Session.Binding.LeftEpoch   = core::epoch_ordinal{ 1U };
			made.Materialization.Session.Binding.RightEpoch  = core::epoch_ordinal{ 1U };
			made.Materialization.ParentDirectory             = parent;
			made.Materialization.HistoryClone                = clone;
			made.Materialization.RetainForSession            = true;
			made.Source.Trace                                = std::make_shared<core::workspace_trace>();
			auto owned                                       = adapter->materialize_agent_workspace(made, { });
			require(owned.has_value(), "a retained workspace borrowing the clone is made");
			seed = made.Source.Trace->Seed;
			std::cout << "LINKED_CLONE_UNICODE:head=" << aHead.substr(0U, 8U) << ":outcome=" << static_cast<unsigned>(seed.Outcome) << ":step=" << static_cast<unsigned>(seed.Step)
					  << ":folders=" << seed.FoldersCloned << ":files=" << seed.FilesCloned << ":written=" << seed.FilesWritten << ":rewritten=" << seed.Rewritten
					  << ":modified=" << seed.Modified << ":untracked=" << seed.Untracked << '\n';
			return std::filesystem::path{ owned->Workspace.Path };
		};
		const auto clean = [](const std::filesystem::path& aTree) {
			require(run_clone_git(aTree / ".git", { "status", "--porcelain" }).empty(), "the workspace is the head, clean");
			require(read_text(aTree / "module7" / "source3.cpp") == "// changed by the pull request\n", "the head's changed file is there");
		};

		// Seeded: every folder, `assets` with its unicode names included, is
		// cloned whole; only `.gitattributes`, beside the clone's `.git`, is
		// cloned on its own. The LFS file is the clone's.
		{
			const auto tree = materialize(head);
			clean(tree);
			require(seed.Outcome == core::workspace_seed_outcome::seeded && seed.Step == core::workspace_seed_step::none, "a head with unicode names in a tracked folder is seeded");
			require(seed.FoldersCloned == 11U && seed.FilesCloned == 1U && seed.Rewritten == 0U && seed.Cleaned == 0U, "the folder holding them is cloned whole, and nothing is written again");
			require(seed.FallbackCheckoutMilliseconds == 0U && seed.FallbackCleanMilliseconds == 0U, "nothing falls back");
			require(read_text(tree / "assets" / lfsName) == content && read_text(tree / "assets" / combiningName) == "a combining mark\n", "the unicode files are the clone's");
		}
		// The LFS file missing from the clone: its folder is still cloned
		// whole, and the file is checked out as its pointer, 129 bytes where
		// the clone's index recorded 1,870. The index takes the written size.
		std::filesystem::remove(clone / "assets" / lfsName);
		{
			const auto tree = materialize(head);
			clean(tree);
			require(seed.Outcome == core::workspace_seed_outcome::seeded && seed.FoldersCloned == 11U, "a file checked out at another size than the clone recorded still seeds");
			require(seed.FilesWritten == 2U && seed.Rewritten == 0U, "the changed file and the missing one are written once");
			require(read_text(tree / "assets" / lfsName) == pointer, "the missing LFS file is its pointer");
		}
		write_text(clone / "assets" / lfsName, content);
		std::filesystem::last_write_time(clone / "assets" / lfsName, old);
		// A head path that still begins with a quote: refused, and every file
		// is checked out.
		{
			const auto tree = materialize(quoted);
			require(run_clone_git(tree / ".git", { "status", "--porcelain" }).empty() && read_text(tree / "\"quoted.txt") == "quoted\n", "the quoted head is checked out whole");
			require(seed.Outcome == core::workspace_seed_outcome::refused && seed.Step == core::workspace_seed_step::none,
					"a listing with a path still quoted is refused, not failed");
		}
		require(read_text(git / "index") == cloneIndex && run_clone_git(git, { "rev-parse", "HEAD" }) == base, "nothing in the clone changed");
	}
	#endif

	/// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24: "Yes just
	/// move it"; with edits or agent commits, "it must be recoverable". A
	/// retained workspace moves to the new head between turns like a `git
	/// pull`; work stops the move unless a reconcile is chosen, and every
	/// reconcile keeps the work; a crash at each step is finished or undone at
	/// the next inspect.
	auto run_workspace_move_contract() -> void
	{
		temporary_root root{ "git-workspace-move" };
		const auto     cacheIsolation = root.Path / "cache";
		require(std::filesystem::create_directory(cacheIsolation), "create the cache isolation");
		std::filesystem::permissions(cacheIsolation, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
		const auto registry = root.Path / "registry";
		auto       adapter  = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
		const auto cache    = repository_path(cacheIsolation, '1');
		initialize_repository(*adapter, cache, application::git_hash_algorithm::sha1);
		const auto commit = [&](const std::vector<std::pair<std::string, std::string>>& aFiles, const std::string& aSubject, const std::optional<std::string>& aParent) {
			auto listing = std::string{ };
			for (const auto& [name, text] : aFiles) {
				listing += "100644 blob " + run_fixture_git(cache, { "hash-object", "-w", "--stdin" }, text) + "\t" + name + "\n";
			}
			auto made = std::vector<std::string>{ "commit-tree", run_fixture_git(cache, { "mktree" }, listing) };
			if (aParent) {
				made.insert(made.end(), { "-p", *aParent });
			}
			return run_fixture_git(cache, made, aSubject + "\n");
		};
		// The pull request's base, the head the conversation was asked at,
		// the head it moved to (README changed, b.txt added), and a rewrite
		// that does not descend from the old head.
		const auto base      = commit({ { "README.md", "base\n" }, { "a.txt", "a\n" } }, "base", std::nullopt);
		const auto old       = commit({ { "README.md", "one\n" }, { "a.txt", "a\n" } }, "old head", base);
		const auto head      = commit({ { "README.md", "two\n" }, { "a.txt", "a\n" }, { "b.txt", "b\n" } }, "new head", old);
		const auto rewritten = commit({ { "README.md", "rewritten\n" }, { "a.txt", "a\n" } }, "rewritten head", base);
		const auto oid       = [](const std::string& aHex) {
			return core::git_commit_oid{ core::git_hash_algorithm::sha1, object<application::git_commit_id>(aHex, application::git_hash_algorithm::sha1).Digest };
		};
		const auto authority   = workspace_authority();
		auto       session     = std::uint64_t{ 30U };
		const auto materialize = [&](const std::optional<std::filesystem::path>& aClone = std::nullopt) {
			const auto parent = root.Path / "neighbourhood";
			std::filesystem::create_directory(parent);
			std::filesystem::permissions(parent, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
			auto made                                        = application::git_agent_workspace_request{ };
			made.Repository                                  = cache;
			made.Materialization.ApplicationSession          = core::application_session_id{ 1U };
			made.Materialization.Authority                   = authority;
			made.Materialization.Session.Id                  = core::agent_session_id{ session++ };
			made.Materialization.Session.Profile             = core::external_terminal_profile_id;
			made.Materialization.Session.Binding.Host        = authority.Host;
			made.Materialization.Session.Binding.Repository  = authority.Repository;
			made.Materialization.Session.Binding.PullRequest = authority.PullRequest;
			made.Materialization.Session.Binding.BaseOid     = oid(base);
			made.Materialization.Session.Binding.HeadOid     = oid(old);
			made.Materialization.Session.Binding.LeftEpoch   = core::epoch_ordinal{ 1U };
			made.Materialization.Session.Binding.RightEpoch  = core::epoch_ordinal{ 1U };
			made.Materialization.ParentDirectory             = parent;
			made.Materialization.HistoryClone                = aClone;
			made.Materialization.RetainForSession            = true;
			auto owned                                       = adapter->materialize_agent_workspace(made, { });
			require(owned.has_value(), "a retained workspace is made at the old head");
			return *owned;
		};
		const auto move = [&](const application::owned_agent_workspace& aWorkspace, const std::string& aHead, const core::conversation_reconcile aReconcile = core::conversation_reconcile::none,
							  const std::string& aSaved = { }) {
			auto request             = application::git_agent_workspace_move_request{ };
			request.Move.Workspace   = aWorkspace;
			request.Repository       = cache;
			request.Move.Head        = oid(aHead);
			request.Move.Base        = oid(base);
			request.Move.Reconcile   = aReconcile;
			request.Move.SavedBranch = aSaved;
			auto result              = adapter->move_agent_workspace(request, { });
			if (!result) {
				std::cerr << "workspace-move:failure=" << static_cast<unsigned>(result.error().Code) << ":detail=" << result.error().Detail << '\n';
			}
			return result;
		};
		const auto git    = [](const application::owned_agent_workspace& aWorkspace) { return std::filesystem::path{ aWorkspace.Workspace.Path } / ".git"; };
		const auto at     = [&](const application::owned_agent_workspace& aWorkspace) { return run_clone_git(git(aWorkspace), { "rev-parse", "HEAD" }); };
		const auto status = [&](const application::owned_agent_workspace& aWorkspace) { return run_clone_git(git(aWorkspace), { "status", "--porcelain=v1", "--untracked-files=all" }); };
		const auto marker = [&](const application::owned_agent_workspace& aWorkspace) { return read_text(git(aWorkspace) / "bpr-owned-workspace"); };
		const auto noRefs = [&](const application::owned_agent_workspace& aWorkspace) {
			return run_clone_git(git(aWorkspace), { "for-each-ref", "refs/bpr/move-target", "refs/bpr/move-restore" }).empty();
		};
		const auto file = [](const application::owned_agent_workspace& aWorkspace, const std::string& aName) { return read_text(std::filesystem::path{ aWorkspace.Workspace.Path } / aName); };
		const auto edit = [](const application::owned_agent_workspace& aWorkspace, const std::string& aName, const std::string& aText) {
			write_text(std::filesystem::path{ aWorkspace.Workspace.Path } / aName, aText);
		};
		const auto agentCommit = [&](const application::owned_agent_workspace& aWorkspace) {
			edit(aWorkspace, "c.txt", "c\n");
			static_cast<void>(run_clone_git(git(aWorkspace), { "add", "c.txt" }));
			static_cast<void>(run_clone_git(git(aWorkspace), { "commit", "--quiet", "--message", "agent commit" }));
		};
		const auto stopped = [&](const application::owned_agent_workspace& aWorkspace, const std::string& aHead) {
			auto moved = adapter->inspect_agent_workspace(aWorkspace, cache, { });
			return moved && moved->Workspace.PinnedHead == std::optional{ oid(aHead) } && noRefs(aWorkspace) && marker(aWorkspace) == moved->OwnershipMarker;
		};

		// A clean move: checked out at the new head, the marker and the journal
		// follow, and the note's history is listed.
		{
			const auto owned = materialize();
			const auto moved = move(owned, head);
			require(moved && moved->Moved && moved->Observed == core::conversation_workspace_state::clean, "a clean workspace moves");
			require(moved->Workspace.Workspace.PinnedHead == std::optional{ oid(head) } && moved->Workspace.RequiredBase == std::optional{ oid(base) } && at(moved->Workspace) == head
						&& status(moved->Workspace).empty() && file(moved->Workspace, "b.txt") == "b\n" && file(moved->Workspace, "README.md") == "two\n",
					"the moved workspace is checked out at the new head");
			require(marker(moved->Workspace) == moved->Workspace.OwnershipMarker && moved->Workspace.OwnershipMarker != owned.OwnershipMarker && noRefs(moved->Workspace),
					"the marker names the new head and no move is left in progress");
			require(read_fixture_journal(owned.LifetimeGuard->Path).find("\"PreviousHead\":\"" + old + "\"") != std::string::npos, "the journal's last line names the head it moved from");
			const auto& history = moved->History;
			require(history.Linear && history.Listed && history.CommitCount == 1U && history.Commits.size() == 1U && history.Commits[0].first == head.substr(0U, 7U)
						&& history.Commits[0].second == "new head" && history.FileCount == 2U && history.Files == std::vector<std::string>{ "README.md", "b.txt" }
						&& history.PreMoveRef.empty() && history.SavedBranch.empty() && !history.Rebased,
					"the history lists the commit and the files between the heads");
			require(adapter->inspect_agent_workspace(moved->Workspace, cache, { }) == moved->Workspace, "the moved workspace resumes");
			// A conversation that was not told of the move resumes at the new head.
			const auto behind = adapter->inspect_agent_workspace(owned, cache, { });
			require(behind && behind->Workspace.PinnedHead == std::optional{ oid(head) } && behind->OwnershipMarker == moved->Workspace.OwnershipMarker,
					"a conversation one move behind its journal resumes at the journal's head");
			// From another process: the record's own lock, not the owner's.
			adapter.reset();
			adapter          = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
			const auto again = move(moved->Workspace, rewritten);
			require(again && again->Moved && at(again->Workspace) == rewritten && file(again->Workspace, "README.md") == "rewritten\n", "a fresh adapter moves it again");
			require(!again->History.Linear && again->History.Listed && again->History.Commits.empty() && again->History.FileCount == 2U, "a rewritten history is said, not listed");
			adapter.reset();
			const auto recovered = git_adapter::recover_installed_agent_workspaces(registry, root.Path / "neighbourhood");
			require(recovered && recovered->Live == 1U && recovered->Recovered == 0U, "startup leaves a moved retained workspace alone");
			adapter = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
		}
		// A workspace borrowing a linked clone that holds only the old head:
		// the new head's objects come from the review's cache.
		{
			const auto clone = root.Path / "clone";
			std::filesystem::create_directories(clone);
			static_cast<void>(run_fixture_git(clone / ".git", { "init", "--quiet" }, { }, false));
			static_cast<void>(run_fixture_git(cache, { "pack-objects", "--revs", (clone / ".git" / "objects" / "pack" / "pack").string() }, old + "\n"));
			const auto owned = materialize(clone);
			require(owned.Workspace.BorrowsHistory, "the workspace borrows the clone");
			const auto alternates = read_text(git(owned) / "objects" / "info" / "alternates");
			const auto moved      = move(owned, head);
			require(moved && moved->Moved && at(moved->Workspace) == head && file(moved->Workspace, "b.txt") == "b\n" && read_text(git(owned) / "objects" / "info" / "alternates") == alternates,
					"a borrowing workspace moves and keeps borrowing");
			require(adapter->inspect_agent_workspace(moved->Workspace, cache, { }).has_value(), "it resumes after the move");
		}
		// Edits, agent commits, or both stop a plain move, and nothing changes.
		{
			const auto owned = materialize();
			edit(owned, "a.txt", "edited\n");
			edit(owned, "note.txt", "untracked\n");
			auto refused = move(owned, head);
			require(refused && !refused->Moved && refused->Observed == core::conversation_workspace_state::local_edits && at(owned) == old
						&& file(owned, "a.txt") == "edited\n" && file(owned, "note.txt") == "untracked\n" && noRefs(owned),
					"edits stop the move and stay as they were");
			agentCommit(owned);
			refused = move(owned, head);
			require(refused && !refused->Moved && refused->Observed == core::conversation_workspace_state::edits_and_commits && file(owned, "a.txt") == "edited\n", "edits and a commit stop it");
			static_cast<void>(run_clone_git(git(owned), { "checkout", "--quiet", "--", "a.txt" }));
			std::filesystem::remove(std::filesystem::path{ owned.Workspace.Path } / "note.txt");
			const auto agentHead = at(owned);
			refused              = move(owned, head);
			require(refused && !refused->Moved && refused->Observed == core::conversation_workspace_state::agent_commits && at(owned) == agentHead, "an agent commit stops it");
			require(stopped(owned, old), "the stopped workspace resumes at the old head");
		}
		// Rebase: the agent's commit and its edit are carried onto the new
		// head, and the edit is uncommitted again.
		{
			const auto owned = materialize();
			agentCommit(owned);
			edit(owned, "a.txt", "edited\n");
			const auto moved = move(owned, head, core::conversation_reconcile::rebase);
			require(moved && moved->Moved && moved->Observed == core::conversation_workspace_state::edits_and_commits && moved->History.Rebased, "a rebase moves the work");
			require(run_clone_git(git(owned), { "rev-list", "--count", head + "..HEAD" }) == "1" && run_clone_git(git(owned), { "log", "-1", "--format=%s" }) == "agent commit"
						&& file(owned, "c.txt") == "c\n" && file(owned, "a.txt") == "edited\n" && file(owned, "b.txt") == "b\n" && status(owned) == "M a.txt",
					"the commit is on the new head and the edit is uncommitted");
			require(moved->History.PreMoveRef == "refs/bpr/pre-move/" + old && run_clone_git(git(owned), { "show", moved->History.PreMoveRef + ":a.txt" }) == "edited", "the pre-move ref keeps the work as it was");
			require(noRefs(owned) && adapter->inspect_agent_workspace(moved->Workspace, cache, { }).has_value(), "the rebased workspace resumes");
		}
		// A rebase that conflicts is undone and names the files.
		{
			const auto owned = materialize();
			edit(owned, "README.md", "agent\n");
			const auto refused = move(owned, head, core::conversation_reconcile::rebase);
			require(refused && !refused->Moved && refused->History.Conflicts == std::vector<std::string>{ "README.md" }, "a conflicting rebase names the file");
			require(at(owned) == old && file(owned, "README.md") == "agent\n" && status(owned) == "M README.md" && marker(owned) == owned.OwnershipMarker && stopped(owned, old),
					"the workspace is put back with its edit uncommitted");
		}
		// Save and move, and ask the agent: the work is kept on the branch,
		// and the workspace moves clean.
		for (const auto reconcile : { core::conversation_reconcile::save_and_move, core::conversation_reconcile::ask_agent }) {
			const auto owned  = materialize();
			const auto branch = "bpr/saved/" + std::to_string(owned.Session.value()) + "/" + old.substr(0U, 7U);
			agentCommit(owned);
			edit(owned, "README.md", "agent\n");
			require(!move(owned, head, reconcile, "not-saved/branch"), "a saved branch outside bpr/saved/ is refused");
			const auto moved = move(owned, head, reconcile, branch);
			require(moved && moved->Moved && moved->History.SavedBranch == branch && at(owned) == head && status(owned).empty(), "the work is saved and the workspace moves clean");
			require(run_clone_git(git(owned), { "show", "refs/heads/" + branch + ":README.md" }) == "agent" && run_clone_git(git(owned), { "show", "refs/heads/" + branch + "~1:c.txt" }) == "c",
					"the saved branch holds the edit and the agent's commit");
		}
		// Objects the cache does not have: refused, and nothing changes.
		{
			const auto owned   = materialize();
			const auto missing = move(owned, std::string(40U, 'e'));
			require(!missing && missing.error().Code == application::git_process_failure::object_unavailable && at(owned) == old && stopped(owned, old), "a head the cache lacks is refused");
		}
		// A workspace of only the pull request's files (a sparse review with
		// no clone) moves with the new head's files: those are checked out,
		// the rest of the head stays absent, and its holes are the new head's.
		{
			const auto prFile = [&](const std::string& aPath, const std::string& aText) {
				auto made = application::git_workspace_file{ };
				made.Path = aPath;
				made.Mode = 0100644U;
				made.Blob = core::git_blob_oid{ core::git_hash_algorithm::sha1,
												object<application::git_blob_id>(run_fixture_git(cache, { "hash-object", "--stdin" }, aText), application::git_hash_algorithm::sha1).Digest };
				made.Bytes.assign(aText.begin(), aText.end());
				return made;
			};
			const auto oldFiles          = application::git_workspace_files{ prFile("README.md", "one\n") };
			const auto headFiles         = application::git_workspace_files{ prFile("README.md", "two\n"), prFile("b.txt", "b\n") };
			const auto materializeSparse = [&] {
				const auto parent                                = root.Path / "neighbourhood";
				auto       made                                  = application::git_agent_workspace_request{ };
				made.Repository                                  = cache;
				made.Materialization.ApplicationSession          = core::application_session_id{ 1U };
				made.Materialization.Authority                   = authority;
				made.Materialization.Session.Id                  = core::agent_session_id{ session++ };
				made.Materialization.Session.Profile             = core::external_terminal_profile_id;
				made.Materialization.Session.Binding.Host        = authority.Host;
				made.Materialization.Session.Binding.Repository  = authority.Repository;
				made.Materialization.Session.Binding.PullRequest = authority.PullRequest;
				made.Materialization.Session.Binding.BaseOid     = oid(base);
				made.Materialization.Session.Binding.HeadOid     = oid(old);
				made.Materialization.Session.Binding.LeftEpoch   = core::epoch_ordinal{ 1U };
				made.Materialization.Session.Binding.RightEpoch  = core::epoch_ordinal{ 1U };
				made.Materialization.ParentDirectory             = parent;
				made.Materialization.RetainForSession            = true;
				made.Source.PullRequestFiles                     = oldFiles;
				auto owned                                       = adapter->materialize_agent_workspace(made, { });
				require(owned && owned->Workspace.Shallow && owned->SparseMissingObjects && !std::filesystem::exists(std::filesystem::path{ owned->Workspace.Path } / "a.txt"),
						"a pull-request-files workspace is made at the old head");
				return *owned;
			};
			const auto moveSparse = [&](const application::owned_agent_workspace& aWorkspace, const core::conversation_reconcile aReconcile = core::conversation_reconcile::none) {
				auto request                  = application::git_agent_workspace_move_request{ };
				request.Move.Workspace        = aWorkspace;
				request.Repository            = cache;
				request.Move.Head             = oid(head);
				request.Move.Base             = oid(base);
				request.Move.Reconcile        = aReconcile;
				request.Move.PullRequestFiles = headFiles;
				auto result                   = adapter->move_agent_workspace(request, { });
				if (!result) {
					std::cerr << "workspace-move-sparse:failure=" << static_cast<unsigned>(result.error().Code) << ":detail=" << result.error().Detail << '\n';
				}
				return result;
			};
			const auto patterns = [&](const application::owned_agent_workspace& aWorkspace) { return read_text(git(aWorkspace) / "info" / "sparse-checkout"); };
			const auto absentAt = [](const application::owned_agent_workspace& aWorkspace, const std::string& aName) {
				return !std::filesystem::exists(std::filesystem::path{ aWorkspace.Workspace.Path } / aName);
			};
			{
				const auto owned = materializeSparse();
				const auto moved = moveSparse(owned);
				require(moved && moved->Moved && at(owned) == head && file(owned, "README.md") == "two\n" && file(owned, "b.txt") == "b\n" && absentAt(owned, "a.txt") && status(owned).empty(),
						"a pull-request-files workspace moves, holding the new head's files only");
				require(moved->Workspace.Workspace.Shallow && !moved->Workspace.RequiredBase && moved->Workspace.SparseMissingObjects && !moved->Workspace.SparseMissingObjects->empty()
							&& patterns(owned) == "/README.md\n/b.txt\n",
						"its holes and patterns are the new head's");
				require(moved->History.Linear && !moved->History.Listed && marker(owned) == moved->Workspace.OwnershipMarker && noRefs(owned)
							&& !std::filesystem::exists(git(owned) / "bpr-sparse-checkout.pre-move"),
						"the note gives the commands, and nothing of the move is left");
				require(adapter->inspect_agent_workspace(moved->Workspace, cache, { }) == moved->Workspace, "the moved workspace resumes");
				const auto behind = adapter->inspect_agent_workspace(owned, cache, { });
				require(behind && behind->Workspace.PinnedHead == std::optional{ oid(head) } && behind->SparseMissingObjects == moved->Workspace.SparseMissingObjects,
						"a conversation one move behind resumes with the new head's holes");
				// Without the new head's files, a cache whose blobs the workspace
				// lacks cannot complete the snapshot.
				auto plain                                    = application::git_agent_workspace_move_request{ };
				plain.Move.Workspace                          = moved->Workspace;
				plain.Repository                              = cache;
				plain.Move.Head                               = oid(rewritten);
				plain.Move.Base                               = oid(base);
				plain.Move.PullRequestFiles                   = headFiles;
				plain.Move.Workspace.Workspace.BorrowsHistory = true;
				require(!adapter->move_agent_workspace(plain, { }), "files for a borrowing workspace are refused");
			}
			// Edits and a new file outside the pull request's files are carried
			// by a rebase, uncommitted again.
			{
				const auto owned = materializeSparse();
				edit(owned, "notes.txt", "agent notes\n");
				const auto refused = moveSparse(owned);
				require(refused && !refused->Moved && refused->Observed == core::conversation_workspace_state::local_edits && at(owned) == old, "edits stop a sparse move too");
				const auto moved = moveSparse(owned, core::conversation_reconcile::rebase);
				require(moved && moved->Moved && at(owned) == head && file(owned, "notes.txt") == "agent notes\n" && file(owned, "b.txt") == "b\n" && status(owned) == "?? notes.txt"
							&& patterns(owned) == "/README.md\n/b.txt\n/notes.txt\n",
						"a rebase carries the new file onto the new head, untracked again and in view");
				require(adapter->inspect_agent_workspace(moved->Workspace, cache, { }).has_value(), "the rebased sparse workspace resumes");
			}
			// A crash at each step: back to the old head with its patterns, or on
			// to the new one.
			for (const auto& [checkpoint, forward] : std::vector<std::pair<std::string, bool>>{
					 { "move-after-patterns", false }, { "move-after-checkout", false }, { "move-after-journal", true }, { "move-after-marker", true } }) {
				const auto owned  = materializeSparse();
				const auto before = patterns(owned);
				edit(owned, "notes.txt", "agent notes\n");
				workspace_crash_at = checkpoint;
				auto crashed       = false;
				try {
					static_cast<void>(moveSparse(owned, core::conversation_reconcile::rebase));
				} catch (const simulated_workspace_crash&) {
					crashed = true;
				}
				require(crashed, "the sparse move reaches " + checkpoint);
				adapter.reset();
				adapter              = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
				const auto expected  = forward ? head : old;
				const auto recovered = adapter->inspect_agent_workspace(owned, cache, { });
				require(recovered && recovered->Workspace.PinnedHead == std::optional{ oid(expected) } && at(owned) == expected && noRefs(owned) && marker(owned) == recovered->OwnershipMarker,
						checkpoint + ": the sparse move is recovered to the " + (forward ? "new" : "old") + " head");
				require(patterns(owned) == (forward ? std::string{ "/README.md\n/b.txt\n/notes.txt\n" } : before) && file(owned, "notes.txt") == "agent notes\n"
							&& file(owned, "README.md") == (forward ? "two\n" : "one\n") && !std::filesystem::exists(git(owned) / "bpr-sparse-checkout.pre-move"),
						checkpoint + ": the patterns match the head and the work is kept");
			}
		}
		// A partial history whose snapshots the cache holds whole moves without
		// files: the history ends at the new head and it has no holes.
		{
			auto owned                 = materialize();
			owned.Workspace.Shallow    = true;
			owned.SparseMissingObjects = std::string{ };
			owned.RequiredBase.reset();
			write_text(git(owned) / "shallow", old + "\n");
			require(adapter->inspect_agent_workspace(owned, cache, { }).has_value(), "a partial-history workspace resumes");
			const auto moved = move(owned, head);
			require(moved && moved->Moved && at(owned) == head && file(owned, "b.txt") == "b\n" && file(owned, "a.txt") == "a\n" && moved->Workspace.SparseMissingObjects == std::optional{ std::string{ } }
						&& !moved->Workspace.RequiredBase && read_text(git(owned) / "shallow").find(head + "\n") != std::string::npos,
					"a partial-history workspace moves with the whole snapshot");
			require(adapter->inspect_agent_workspace(moved->Workspace, cache, { }).has_value(), "it resumes after the move");
		}
		// The ownership record: a move past half its bound compacts it first, so
		// a workspace moves as often as the head does. The record's lines are
		// filled with moves back and forth to just under the old bound, where a
		// move used to be refused.
		{
			const auto owned = materialize();
			const auto first = move(owned, head);
			require(first && first->Moved, "the workspace moves once");
			const auto journal = std::filesystem::path{ owned.LifetimeGuard->Path };
			const auto fill    = [&] {
				auto       text = read_fixture_journal(journal);
				const auto last = text.substr(text.rfind('\n', text.size() - 2U) + 1U);
				auto       back = last;
				const auto swap = [&](std::string& aLine, const std::string& aFrom, const std::string& aTo) {
					aLine.replace(aLine.find("\"Head\":\"" + aFrom + "\""), 8U + aFrom.size() + 1U, "\"Head\":\"" + aTo + "\"");
					aLine.replace(aLine.find("\"PreviousHead\":\"" + aTo + "\""), 16U + aTo.size() + 1U, "\"PreviousHead\":\"" + aFrom + "\"");
				};
				swap(back, head, old);
				while (text.size() + 2U * last.size() < 63U * 1024U) {
					text += back + last;
				}
				write_fixture_journal(journal, text);
				std::filesystem::permissions(journal, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace);
				return text.size();
			};
			const auto filled = fill();
			require(filled > 60U * 1024U && adapter->inspect_agent_workspace(first->Workspace, cache, { }).has_value(), "the filled record reads as moved many times");
			adapter.reset();
			adapter         = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
			const auto next = move(first->Workspace, rewritten);
			require(next && next->Moved && at(owned) == rewritten, "a record at the old bound is compacted, and the workspace moves");
			const auto compacted = read_fixture_journal(journal);
			require(compacted.size() < 16U * 1024U && compacted.find('%') == std::string::npos && std::ranges::count(compacted, '\n') == 7
						&& compacted.find("\"PreviousHead\":\"" + head + "\"") != std::string::npos,
					"the record holds its retained lines at the last head, that move, and this one");
			require(adapter->inspect_agent_workspace(next->Workspace, cache, { }) == next->Workspace, "the compacted record resumes");
			adapter.reset();
			const auto recovered = git_adapter::recover_installed_agent_workspaces(registry, root.Path / "neighbourhood");
			require(recovered && recovered->Recovered == 0U, "startup reads the compacted record");
			adapter = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
			for (auto count = 0; count < 3; ++count) {
				const auto previous = adapter->inspect_agent_workspace(next->Workspace, cache, { });
				require(previous.has_value(), "it resumes before each later move");
			}
			// A crash at each step of the compaction: inspect reads the record
			// as it stands, and the next move or startup finishes or undoes the
			// compaction, then moves.
			for (const auto& checkpoint : { std::string{ "compact-after-copy" }, std::string{ "compact-after-mark" }, std::string{ "compact-after-body" }, std::string{ "compact-after-lead" } }) {
				const auto crashedOwned = materialize();
				const auto once         = move(crashedOwned, head);
				require(once && once->Moved, checkpoint + ": the workspace moves once");
				const auto crashedJournal = std::filesystem::path{ crashedOwned.LifetimeGuard->Path };
				auto       text           = read_fixture_journal(crashedJournal);
				const auto last           = text.substr(text.rfind('\n', text.size() - 2U) + 1U);
				auto       back           = last;
				back.replace(back.find("\"Head\":\"" + head + "\""), 8U + head.size() + 1U, "\"Head\":\"" + old + "\"");
				back.replace(back.find("\"PreviousHead\":\"" + old + "\""), 16U + old.size() + 1U, "\"PreviousHead\":\"" + head + "\"");
				while (text.size() + 2U * last.size() < 40U * 1024U) {
					text += back + last;
				}
				write_fixture_journal(crashedJournal, text);
				std::filesystem::permissions(crashedJournal, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace);
				adapter.reset();
				adapter            = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
				workspace_crash_at = checkpoint;
				auto crashed       = false;
				try {
					static_cast<void>(move(once->Workspace, rewritten));
				} catch (const simulated_workspace_crash&) {
					crashed = true;
				}
				require(crashed && read_fixture_journal(crashedJournal).find('%') != std::string::npos, "the compaction reaches " + checkpoint);
				adapter.reset();
				adapter = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
				require(adapter->inspect_agent_workspace(once->Workspace, cache, { }) == once->Workspace && at(crashedOwned) == head,
						checkpoint + ": the record reads at the head it had, and Git is unchanged");
				if (checkpoint == "compact-after-copy" || checkpoint == "compact-after-lead") {
					adapter.reset();
					const auto started = git_adapter::recover_installed_agent_workspaces(registry, root.Path / "neighbourhood");
					require(started && started->Recovered == 0U && read_fixture_journal(crashedJournal).find('%') == std::string::npos, checkpoint + ": startup finishes or undoes the compaction");
					adapter = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
				}
				const auto again = move(once->Workspace, rewritten);
				require(again && again->Moved && at(crashedOwned) == rewritten && read_fixture_journal(crashedJournal).find('%') == std::string::npos && read_fixture_journal(crashedJournal).size() < 16U * 1024U,
						checkpoint + ": the next move finishes the compaction and moves");
			}
		}
	#if defined(Q_OS_UNIX)
		// A turn running holds the record's lock shared: busy, and nothing changes.
		{
			const auto owned = materialize();
			const auto guard = ::open(owned.LifetimeGuard->Path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
			require(guard >= 0 && ::flock(guard, LOCK_SH | LOCK_NB) == 0, "a turn's lock is taken");
			const auto busy = move(owned, head);
			static_cast<void>(::close(guard));
			require(busy && !busy->Moved && busy->Observed == core::conversation_workspace_state::busy && at(owned) == old, "a workspace a turn holds is busy");
			require(move(owned, head).value().Moved, "it moves once the turn ends");
		}
	#endif
		// A crash at each new checkpoint: before the journal line the next
		// inspect undoes the move, after it the move is finished. Journal,
		// marker and Git agree either way, and the edit is never lost.
		for (const auto& [checkpoint, forward] : std::vector<std::pair<std::string, bool>>{
				 { "move-after-wip", false }, { "move-after-target", false }, { "move-after-checkout", false }, { "move-after-journal", true }, { "move-after-marker", true } }) {
			const auto owned = materialize();
			edit(owned, "a.txt", "edited\n");
			workspace_crash_at = checkpoint;
			auto crashed       = false;
			try {
				static_cast<void>(move(owned, head, core::conversation_reconcile::rebase));
			} catch (const simulated_workspace_crash&) {
				crashed = true;
			}
			require(crashed, "the move reaches " + checkpoint);
			adapter.reset();
			adapter              = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
			const auto expected  = forward ? head : old;
			const auto recovered = adapter->inspect_agent_workspace(owned, cache, { });
			require(recovered && recovered->Workspace.PinnedHead == std::optional{ oid(expected) } && at(owned) == expected, checkpoint + ": recovered to the " + (forward ? "new" : "old") + " head");
			require(marker(owned) == recovered->OwnershipMarker && noRefs(owned) && file(owned, "a.txt") == "edited\n" && status(owned) == "M a.txt",
					checkpoint + ": the marker agrees and the edit is uncommitted");
			if (forward) {
				const auto finished = move(owned, head);
				require(finished && finished->Moved && finished->Workspace == *recovered, checkpoint + ": moving again reports the finished move");
			} else {
				const auto retried = move(owned, head, core::conversation_reconcile::rebase);
				require(retried && retried->Moved && at(owned) != old && file(owned, "a.txt") == "edited\n", checkpoint + ": the undone move can be made again");
			}
		}
	}

	#if defined(Q_OS_UNIX)
	/// RFC-BPR-0096. The agent can write its retained workspace's `.git/config`,
	/// the files it includes, its hooks and its attributes. BetterPullReview's
	/// own Git runs there to inspect, recover and move the workspace, outside
	/// the agent's sandbox, so none of those may start a program: every key
	/// that names one points at a script leaving its own sentinel, and after
	/// seeding, inspect, a move with each reconcile, a crash recovery and
	/// cleanup no sentinel exists and nothing is written outside the workspace.
	/// The fixture's own Git, run last on the same workspace, does leave one.
	auto run_workspace_git_isolation_contract() -> void
	{
		temporary_root root{ "git-workspace-isolation" };
		const auto     cacheIsolation = root.Path / "cache";
		require(std::filesystem::create_directory(cacheIsolation), "create the cache isolation");
		std::filesystem::permissions(cacheIsolation, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
		const auto registry = root.Path / "registry";
		auto       adapter  = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
		const auto cache    = repository_path(cacheIsolation, '1');
		initialize_repository(*adapter, cache, application::git_hash_algorithm::sha1);
		const auto tree = [&](const std::vector<std::pair<std::string, std::string>>& aFiles) {
			auto listing = std::string{ };
			for (const auto& [name, text] : aFiles) {
				listing += "100644 blob " + run_fixture_git(cache, { "hash-object", "-w", "--stdin" }, text) + "\t" + name + "\n";
			}
			return run_fixture_git(cache, { "mktree" }, listing);
		};
		// The pull request's own `.gitattributes` names drivers too; at
		// seeding no configuration defines them.
		const auto attributes = std::pair{ std::string{ ".gitattributes" }, std::string{ "*.inc filter=included diff=evil merge=evil\n" } };
		const auto base       = run_fixture_git(cache, { "commit-tree", tree({ attributes, { "README.md", "base\n" }, { "a.txt", "a\n" }, { "x.proc", "base\n" }, { "y.inc", "base\n" } }) }, "base\n");
		const auto old        = run_fixture_git(cache, { "commit-tree", tree({ attributes, { "README.md", "one\n" }, { "a.txt", "a\n" }, { "x.proc", "old\n" }, { "y.inc", "old\n" } }), "-p", base }, "old head\n");
		// The new head is signed, as a commit made on GitHub is: listing it
		// with `log.showSignature` would start `gpg.program`.
		const auto signedHead = std::string{ "tree " } + tree({ attributes, { "README.md", "two\n" }, { "a.txt", "a\n" }, { "b.txt", "b\n" }, { "x.proc", "new\n" }, { "y.inc", "new\n" } }) + "\nparent " + old
			+ "\nauthor Fixture <fixture@betterpullreview.invalid> 946684800 +0000\ncommitter Fixture <fixture@betterpullreview.invalid> 946684800 +0000\n"
			  "gpgsig -----BEGIN PGP SIGNATURE-----\n \n -----END PGP SIGNATURE-----\n\nsigned new head\n";
		const auto head = run_fixture_git(cache, { "hash-object", "-t", "commit", "-w", "--stdin" }, signedHead);
		const auto oid  = [](const std::string& aHex) {
			return core::git_commit_oid{ core::git_hash_algorithm::sha1, object<application::git_commit_id>(aHex, application::git_hash_algorithm::sha1).Digest };
		};

		// Every key that can name a program, its own script and sentinel.
		const auto sentinels = root.Path / "sentinels";
		const auto programs  = root.Path / "programs";
		const auto elsewhere = root.Path / "elsewhere";
		for (const auto& directory : { sentinels, programs, elsewhere }) {
			require(std::filesystem::create_directory(directory), "create " + directory.filename().string());
		}
		const auto program = [&](const std::string& aName, const std::string_view aTail = "cat\n") {
			const auto path = programs / aName;
			write_text(path, "#!/bin/sh\n: > '" + (sentinels / aName).string() + "'\n" + std::string{ aTail });
			std::filesystem::permissions(path, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
			return path.string();
		};
		const auto included = root.Path / "included-config";
		write_text(included, "[filter \"included\"]\n\tclean = \"" + program("included-clean") + "\"\n\tsmudge = \"" + program("included-smudge") + "\"\n");
		const auto agentHooks = root.Path / "agent-hooks";
		require(std::filesystem::create_directory(agentHooks), "create the agent's hooks path");
		const auto hookNames = std::vector<std::string>{ "pre-commit", "prepare-commit-msg", "commit-msg", "post-commit", "post-checkout", "post-rewrite", "pre-rebase", "reference-transaction", "post-index-change" };
		for (const auto& name : hookNames) {
			static_cast<void>(program("hooks-path-" + name, "exit 0\n"));
			std::filesystem::copy_file(programs / ("hooks-path-" + name), agentHooks / name);
			static_cast<void>(program("git-dir-" + name, "exit 0\n"));
		}
		const auto hostileConfig = std::string{ "[core]\n\tfsmonitor = \"" } + program("fsmonitor", "exit 1\n") + "\"\n\teditor = \"" + program("editor", "exit 0\n") + "\"\n\tpager = \""
			+ program("pager") + "\"\n\taskPass = \"" + program("askpass", "exit 1\n") + "\"\n\tsshCommand = \"" + program("ssh", "exit 1\n") + "\"\n\talternateRefsCommand = \""
			+ program("alternate-refs", "exit 0\n") + "\"\n\thooksPath = \"" + agentHooks.string() + "\"\n\tworktree = \"" + elsewhere.string() + "\"\n"
			+ "[sequence]\n\teditor = \"" + program("sequence-editor", "exit 0\n") + "\"\n"
			+ "[diff]\n\texternal = \"" + program("diff-external", "exit 0\n") + "\"\n"
			+ "[diff \"evil\"]\n\ttextconv = \"" + program("textconv") + "\"\n\tcommand = \"" + program("diff-command", "exit 0\n") + "\"\n"
			+ "[filter \"evil\"]\n\tclean = \"" + program("clean") + "\"\n\tsmudge = \"" + program("smudge") + "\"\n\trequired = true\n"
			+ "[filter \"proc\"]\n\tprocess = \"" + program("process", "exit 1\n") + "\"\n"
			+ "[merge \"evil\"]\n\tdriver = \"" + program("merge-driver", "exit 0\n") + " %O %A %B\"\n"
			+ "[gpg]\n\tprogram = \"" + program("gpg", "exit 1\n") + "\"\n[gpg \"ssh\"]\n\tprogram = \"" + program("gpg-ssh", "exit 1\n") + "\"\n"
			+ "[log]\n\tshowSignature = true\n[commit]\n\tgpgSign = true\n"
			+ "[credential]\n\thelper = \"" + program("credential", "exit 1\n") + "\"\n"
			+ "[rebase]\n\tbackend = apply\n\tupdateRefs = true\n[rerere]\n\tenabled = true\n\tautoUpdate = true\n[color]\n\tui = always\n"
			+ "[include]\n\tpath = \"" + included.string() + "\"\n";

		auto       session     = std::uint64_t{ 60U };
		const auto authority   = workspace_authority();
		const auto parent      = root.Path / "neighbourhood";
		const auto materialize = [&] {
			std::filesystem::create_directory(parent);
			std::filesystem::permissions(parent, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
			auto made                                        = application::git_agent_workspace_request{ };
			made.Repository                                  = cache;
			made.Materialization.ApplicationSession          = core::application_session_id{ 1U };
			made.Materialization.Authority                   = authority;
			made.Materialization.Session.Id                  = core::agent_session_id{ session++ };
			made.Materialization.Session.Profile             = core::external_terminal_profile_id;
			made.Materialization.Session.Binding.Host        = authority.Host;
			made.Materialization.Session.Binding.Repository  = authority.Repository;
			made.Materialization.Session.Binding.PullRequest = authority.PullRequest;
			made.Materialization.Session.Binding.BaseOid     = oid(base);
			made.Materialization.Session.Binding.HeadOid     = oid(old);
			made.Materialization.Session.Binding.LeftEpoch   = core::epoch_ordinal{ 1U };
			made.Materialization.Session.Binding.RightEpoch  = core::epoch_ordinal{ 1U };
			made.Materialization.ParentDirectory             = parent;
			made.Materialization.RetainForSession            = true;
			auto owned                                       = adapter->materialize_agent_workspace(made, { });
			require(owned.has_value(), "a retained workspace is made at the old head");
			return *owned;
		};
		const auto move = [&](const application::owned_agent_workspace& aWorkspace, const core::conversation_reconcile aReconcile, const std::string& aSaved = { }) {
			auto request             = application::git_agent_workspace_move_request{ };
			request.Move.Workspace   = aWorkspace;
			request.Repository       = cache;
			request.Move.Head        = oid(head);
			request.Move.Base        = oid(base);
			request.Move.Reconcile   = aReconcile;
			request.Move.SavedBranch = aSaved;
			return adapter->move_agent_workspace(request, { });
		};
		const auto path = [](const application::owned_agent_workspace& aWorkspace) { return std::filesystem::path{ aWorkspace.Workspace.Path }; };
		const auto file = [&](const application::owned_agent_workspace& aWorkspace, const std::string& aName) { return read_text(path(aWorkspace) / aName); };
		const auto edit = [&](const application::owned_agent_workspace& aWorkspace, const std::string& aName, const std::string& aText) { write_text(path(aWorkspace) / aName, aText); };
		// HEAD as its file says, without a Git that would read the hostile configuration.
		const auto at = [&](const application::owned_agent_workspace& aWorkspace) {
			auto text = read_text(path(aWorkspace) / ".git" / "HEAD");
			if (text.starts_with("ref: ")) {
				text = read_text(path(aWorkspace) / ".git" / text.substr(5U, text.find('\n') - 5U));
			}
			return text.substr(0U, text.find('\n'));
		};
		const auto agentCommit = [&](const application::owned_agent_workspace& aWorkspace) {
			edit(aWorkspace, "c.txt", "c\n");
			static_cast<void>(run_clone_git(path(aWorkspace) / ".git", { "add", "c.txt" }));
			static_cast<void>(run_clone_git(path(aWorkspace) / ".git", { "commit", "--quiet", "--message", "agent commit" }));
		};
		// The agent's configuration, hooks and attributes. Every tracked file
		// is left older than the index records, so any Git refreshing the
		// index runs the clean filter on it.
		const auto hostile = [&](const application::owned_agent_workspace& aWorkspace) {
			const auto git = path(aWorkspace) / ".git";
			write_text(git / "config", read_text(git / "config") + hostileConfig);
			std::filesystem::create_directories(git / "hooks");
			std::filesystem::create_directories(git / "info");
			for (const auto& name : hookNames) {
				std::filesystem::copy_file(programs / ("git-dir-" + name), git / "hooks" / name, std::filesystem::copy_options::overwrite_existing);
			}
			write_text(git / "info" / "attributes", "* filter=evil diff=evil merge=evil\n*.proc filter=proc\n*.inc filter=included\n");
			const auto stale = std::filesystem::file_time_type::clock::now() - std::chrono::hours{ 24 * 365 };
			for (const auto& entry : std::filesystem::directory_iterator{ path(aWorkspace) }) {
				if (entry.is_regular_file()) {
					std::filesystem::last_write_time(entry.path(), stale);
				}
			}
		};
		const auto fired = [&] {
			auto names = std::string{ };
			for (const auto& entry : std::filesystem::directory_iterator{ sentinels }) {
				names += entry.path().filename().string() + " ";
			}
			return names;
		};
		const auto untouched = [&](const std::string& aStep) {
			const auto names = fired();
			if (!names.empty()) {
				std::cerr << "workspace-git-isolation:" << aStep << ":fired=" << names << '\n';
			}
			require(names.empty(), aStep + ": no program the agent configured runs");
			require(std::filesystem::is_empty(elsewhere), aStep + ": nothing is written to the agent's core.worktree");
		};

		// Seeding: the pull request's attributes name drivers nobody defines.
		auto seeded = materialize();
		untouched("seeding");
		require(file(seeded, "y.inc") == "old\n" && file(seeded, "x.proc") == "old\n", "the seeded files are the head's, unfiltered");

		// Inspect, and a plain move the agent's edit stops: status and rev-parse run.
		hostile(seeded);
		require(adapter->inspect_agent_workspace(seeded, cache, { }).has_value(), "a hostile workspace is inspected");
		untouched("inspect");
		edit(seeded, "a.txt", "edited\n");
		const auto stopped = move(seeded, core::conversation_reconcile::none);
		require(stopped && !stopped->Moved && stopped->Observed == core::conversation_workspace_state::local_edits && at(seeded) == old, "the edit stops a plain move");
		untouched("move without a reconcile");

		// A clean move: checkout, smudge for every file it writes, and the
		// signed history listed.
		{
			const auto owned = materialize();
			hostile(owned);
			const auto moved = move(owned, core::conversation_reconcile::none);
			require(moved && moved->Moved && at(owned) == head && file(owned, "x.proc") == "new\n" && file(owned, "y.inc") == "new\n" && file(owned, "b.txt") == "b\n",
					"a clean hostile workspace moves, its files unfiltered");
			require(moved->History.Listed && moved->History.CommitCount == 1U && moved->History.Commits[0].second == "signed new head", "the signed head is listed");
			untouched("clean move");
		}
		// Rebase: add, commit, rebase, log and reset carry the work over.
		{
			const auto owned = materialize();
			agentCommit(owned);
			hostile(owned);
			edit(owned, "a.txt", "edited\n");
			const auto moved = move(owned, core::conversation_reconcile::rebase);
			require(moved && moved->Moved && moved->History.Rebased && file(owned, "a.txt") == "edited\n" && file(owned, "c.txt") == "c\n" && file(owned, "x.proc") == "new\n",
					"a hostile workspace rebases");
			untouched("rebase");
		}
		// A rebase whose merge the agent's driver would resolve: it conflicts,
		// and the undo (abort, checkout, reset) runs.
		{
			const auto owned = materialize();
			hostile(owned);
			edit(owned, "README.md", "agent\n");
			const auto refused = move(owned, core::conversation_reconcile::rebase);
			require(refused && !refused->Moved && refused->History.Conflicts == std::vector<std::string>{ "README.md" }, "the merge driver does not resolve the conflict");
			require(at(owned) == old && file(owned, "README.md") == "agent\n", "the conflicting rebase is undone");
			untouched("conflicting rebase");
		}
		// Save and move, and ask the agent.
		for (const auto reconcile : { core::conversation_reconcile::save_and_move, core::conversation_reconcile::ask_agent }) {
			const auto owned = materialize();
			agentCommit(owned);
			hostile(owned);
			edit(owned, "README.md", "agent\n");
			const auto moved = move(owned, reconcile, "bpr/saved/" + std::to_string(owned.Session.value()) + "/" + old.substr(0U, 7U));
			require(moved && moved->Moved && at(owned) == head && file(owned, "README.md") == "two\n", "the work is saved and the hostile workspace moves");
			untouched(reconcile == core::conversation_reconcile::save_and_move ? "save and move" : "ask the agent");
		}
		// A crash before the journal line: the next inspect undoes the move.
		{
			const auto owned = materialize();
			hostile(owned);
			edit(owned, "a.txt", "edited\n");
			workspace_crash_at = "move-after-target";
			auto crashed       = false;
			try {
				static_cast<void>(move(owned, core::conversation_reconcile::rebase));
			} catch (const simulated_workspace_crash&) {
				crashed = true;
			}
			require(crashed, "the move reaches move-after-target");
			adapter.reset();
			adapter              = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
			const auto recovered = adapter->inspect_agent_workspace(owned, cache, { });
			require(recovered && at(owned) == old && file(owned, "a.txt") == "edited\n", "the crashed move is undone");
			untouched("crash recovery");
		}
		// Cleanup.
		{
			const auto owned = materialize();
			hostile(owned);
			require(adapter->cleanup_agent_workspace(owned, { }).has_value() && !std::filesystem::exists(path(owned)), "a hostile workspace is cleaned up");
			untouched("cleanup");
		}
		// A configured hook is outside the private hooks path: refused.
		{
			const auto owned = materialize();
			const auto git   = path(owned) / ".git";
			write_text(git / "config", read_text(git / "config") + "[hook \"lint\"]\n\tcommand = \"" + program("configured-hook", "exit 0\n") + "\"\n\tevent = post-checkout\n");
			const auto refused = move(owned, core::conversation_reconcile::none);
			require(!refused && refused.error().Code == application::git_process_failure::invalid_repository && at(owned) == old, "a configured hook refuses the move");
			untouched("configured hook");
		}

		// The control: the fixture's own Git, which reads the workspace's
		// configuration, runs the agent's programs in the same workspace. Its
		// exit is not asserted: the failing process filter fails the checkout.
		QProcess control;
		control.setProgram(QString::fromStdString(BPR_TEST_GIT_EXECUTABLE));
		control.setArguments({ QString::fromStdString("--git-dir=" + (path(seeded) / ".git").string()), QStringLiteral("checkout"), QStringLiteral("--quiet"), QStringLiteral("--force"),
							   QStringLiteral("--detach"), QString::fromStdString(base) });
		auto controlEnvironment = QProcessEnvironment::systemEnvironment();
		controlEnvironment.insert("GIT_CONFIG_NOSYSTEM", "1");
		controlEnvironment.insert("GIT_CONFIG_GLOBAL", QString::fromStdString((root.Path / "fixture-global-config").string()));
		control.setProcessEnvironment(controlEnvironment);
		control.setWorkingDirectory(QString::fromStdString(path(seeded).string()));
		control.start();
		require(control.waitForStarted(5000) && control.waitForFinished(120000), "the control Git finishes");
		require(std::filesystem::exists(sentinels / "smudge") && std::filesystem::exists(sentinels / "fsmonitor") && std::filesystem::exists(sentinels / "process"),
				"the hostile configuration runs its programs under a Git that reads it: " + fired());
	}
	#endif
#endif

	auto run_borrowed_history_workspace_contract(const bool aInventoryControl = false, const bool aRetained = false) -> void
	{
		temporary_root root{ "git-borrowed-history-workspace" };
		temporary_root cacheRoot{ "git-workspace-copy-source" };
		// [[BPR-1940]]. The command's one read-only alternate must retain
		// separators and quotes as path bytes, never as extra object stores.
#if defined(_WIN32)
		const auto cacheIsolation = cacheRoot.Path / "cache; with spaces";
#else
		const auto cacheIsolation = cacheRoot.Path / std::filesystem::path{ u8"cache: with \"quote\" \\ tab\t line\n é" };
#endif
		require(std::filesystem::create_directory(cacheIsolation), "create an owned special-path cache isolation");
		std::filesystem::permissions(cacheIsolation, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
		const auto registry = aRetained ? std::optional{ root.Path / "registry" } : std::nullopt;
		auto       adapter  = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
		// The complete cache: the base and the head with their whole history.
		const auto cache = repository_path(cacheIsolation, '1');
		initialize_repository(*adapter, cache, application::git_hash_algorithm::sha1);
		const auto code     = run_fixture_git(cache, { "hash-object", "-w", "--stdin" }, "int main() { return 0; }\n");
		const auto nested   = run_fixture_git(cache, { "mktree" }, "100644 blob " + code + "\tmain.cpp\n");
		const auto oldText  = run_fixture_git(cache, { "hash-object", "-w", "--stdin" }, "the base's readme\n");
		const auto newText  = run_fixture_git(cache, { "hash-object", "-w", "--stdin" }, "the head's readme\n");
		const auto baseTree = run_fixture_git(cache, { "mktree" }, "100644 blob " + oldText + "\tREADME.md\n040000 tree " + nested + "\tsrc\n");
		const auto headTree = run_fixture_git(cache, { "mktree" }, "100644 blob " + newText + "\tREADME.md\n040000 tree " + nested + "\tsrc\n");
		const auto base     = run_fixture_git(cache, { "commit-tree", baseTree }, "base\n");
		const auto head     = run_fixture_git(cache, { "commit-tree", headTree, "-p", base }, "head\n");

		// The reviewer's clone: a working tree whose .git holds the base only.
		const auto clone = root.Path / "clone";
		std::filesystem::create_directories(clone);
		static_cast<void>(run_fixture_git(clone / ".git", { "init", "--quiet" }, { }, false));
		static_cast<void>(run_fixture_git(cache, { "pack-objects", "--revs", (clone / ".git" / "objects" / "pack" / "pack").string() }, base + "\n"));
		if (aInventoryControl) {
			const auto cachedBefore       = file_inventory(clone, inventory_reader::cached_entry);
			const auto cachedAfter        = file_inventory(clone, inventory_reader::cached_entry);
			const auto freshBefore        = file_inventory(clone, inventory_reader::current_handle);
			const auto freshAfter         = file_inventory(clone, inventory_reader::current_handle);
			const auto cachedAfterHandles = file_inventory(clone, inventory_reader::cached_entry);
			std::cout << "GIT_CLONE_INVENTORY_CONTROL cached_equal_without_operation=" << (cachedBefore == cachedAfter)
					  << " cached_vs_handle_equal_without_operation=" << (cachedBefore == freshBefore)
					  << " handle_equal_without_operation=" << (freshBefore == freshAfter)
					  << " cached_equal_after_handles_without_operation=" << (cachedBefore == cachedAfterHandles) << '\n';
			report_inventory_changes(cachedBefore, cachedAfter, "cached-no-operation");
			report_inventory_changes(cachedBefore, freshBefore, "cached-vs-handle-no-operation");
			report_inventory_changes(cachedBefore, cachedAfterHandles, "cached-after-handles-no-operation");
			require(freshBefore == freshAfter, "current clone metadata stays exact with no adapter operation");
		}
		const auto cloneBefore = file_inventory(clone);

		temporary_root workspaceParent{ "git-borrowed-history-workspace-parent" };
		const auto     neighbourhood = aRetained ? root.Path / "retained-neighbourhood" : workspaceParent.Path;
		if (aRetained) {
			std::filesystem::create_directory(neighbourhood);
			std::filesystem::permissions(neighbourhood, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
		}
		const auto authority = workspace_authority();
		const auto oid       = [](const std::string& aHex) {
			return core::git_commit_oid{ core::git_hash_algorithm::sha1, object<application::git_commit_id>(aHex, application::git_hash_algorithm::sha1).Digest };
		};
		const auto request = [&](const std::uint64_t aSession, std::optional<std::filesystem::path> aClone) {
			auto made                                        = application::git_agent_workspace_request{ };
			made.Repository                                  = cache;
			made.Materialization.ApplicationSession          = core::application_session_id{ 1U };
			made.Materialization.Authority                   = authority;
			made.Materialization.Session.Id                  = core::agent_session_id{ aSession };
			made.Materialization.Session.Profile             = core::external_terminal_profile_id;
			made.Materialization.Session.Binding.Host        = authority.Host;
			made.Materialization.Session.Binding.Repository  = authority.Repository;
			made.Materialization.Session.Binding.PullRequest = authority.PullRequest;
			made.Materialization.Session.Binding.BaseOid     = oid(base);
			made.Materialization.Session.Binding.HeadOid     = oid(head);
			made.Materialization.Session.Binding.LeftEpoch   = core::epoch_ordinal{ 1U };
			made.Materialization.Session.Binding.RightEpoch  = core::epoch_ordinal{ 1U };
			made.Materialization.ParentDirectory             = neighbourhood;
			made.Materialization.HistoryClone                = std::move(aClone);
			return made;
		};

		const auto headOnlyPack = root.Path / "head-only";
		const auto headOnlyHash = aRetained ? run_fixture_git(cache, { "pack-objects", headOnlyPack.string() }, head + "\n") : std::string{ };
		const auto cacheBefore  = file_inventory(cache);
		if (aRetained) {
			const auto sparseRegistry               = root.Path / "sparse-registry";
			auto       sparseAdapter                = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, sparseRegistry);
			auto       sparse                       = request(11U, std::nullopt);
			sparse.Materialization.RetainForSession = true;
			sparse.Materialization.ParentDirectory  = root.Path / "sparse-neighbourhood";
			std::filesystem::create_directory(sparse.Materialization.ParentDirectory);
			std::filesystem::permissions(sparse.Materialization.ParentDirectory, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);
			auto file        = application::git_workspace_file{ };
			file.Path        = "src/main.cpp";
			file.Mode        = 0100644U;
			file.Blob        = core::git_blob_oid{ core::git_hash_algorithm::sha1, object<application::git_blob_id>(code, application::git_hash_algorithm::sha1).Digest };
			const auto bytes = std::string{ "int main() { return 0; }\n" };
			file.Bytes.assign(bytes.begin(), bytes.end());
			sparse.Source.PullRequestFiles = std::vector{ file };
			const auto owned               = sparseAdapter->materialize_agent_workspace(sparse, { });
			require(owned && owned->Workspace.Shallow && owned->SparseMissingObjects && !owned->SparseMissingObjects->empty(), "retained sparse workspace captures its original unselected object holes");
			const auto tree = std::filesystem::path{ owned->Workspace.Path };
			require(!std::filesystem::exists(tree / "README.md") && sparseAdapter->inspect_agent_workspace(*owned, cache, { }).has_value(), "unselected missing blobs remain allowed");
			write_text(tree / "src" / "main.cpp", "allowed agent edit\n");
			write_text(tree / "retained-note", "keep\n");
			sparseAdapter.reset();
			sparseAdapter = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, sparseRegistry);
			require(sparseAdapter->inspect_agent_workspace(*owned, cache, { }).has_value(), "sparse object evidence remains valid through fresh adapter and allowed edits");
			auto legacy = *owned;
			legacy.SparseMissingObjects.reset();
			require(!sparseAdapter->inspect_agent_workspace(legacy, cache, { }), "old sparse state without original object evidence refuses rather than inferring from its mutable index");
			const auto blob = tree / ".git" / "objects" / code.substr(0U, 2U) / code.substr(2U);
			require(std::filesystem::remove(blob) && !sparseAdapter->inspect_agent_workspace(*owned, cache, { }), "deleting a selected required blob refuses sparse resume");
			require(read_text(tree / "src" / "main.cpp") == "allowed agent edit\n" && read_text(tree / "retained-note") == "keep\n", "failed object inspection preserves all allowed work");
			static_cast<void>(run_fixture_git(tree / ".git", { "hash-object", "-w", "--stdin" }, bytes));
			require(sparseAdapter->inspect_agent_workspace(*owned, cache, { }).has_value(), "restoring the selected object repairs availability without resetting agent files");
			// Leave the commit available while removing its packed tree closure.
			for (const auto& entry : std::filesystem::directory_iterator{ tree / ".git" / "objects" / "pack" }) {
				std::filesystem::rename(entry.path(), tree / entry.path().filename());
			}
			for (const auto suffix : { ".pack", ".idx" }) {
				std::filesystem::copy_file(headOnlyPack.string() + "-" + headOnlyHash + suffix, tree / ".git" / "objects" / "pack" / (std::string{ "head-only" } + suffix));
			}
			require(!sparseAdapter->inspect_agent_workspace(*owned, cache, { }), "a missing head tree cannot be treated as an allowed unselected blob hole");
			report_inventory_changes(cacheBefore, file_inventory(cache), "sparse-cache");
			report_inventory_changes(cloneBefore, file_inventory(clone), "sparse-clone");
			require(file_inventory(cache) == cacheBefore && file_inventory(clone) == cloneBefore, "sparse inspection never writes to the source cache or linked clone");
		}

		if (aRetained) {
			auto retained                             = request(10U, clone);
			retained.Materialization.RetainForSession = true;
			const auto owned                          = adapter->materialize_agent_workspace(retained, { });
			if (!owned) {
				std::cerr << "retained-materialization:failure=" << static_cast<unsigned>(owned.error().Code) << ":detail=" << owned.error().Detail << '\n';
			}
			require(owned.has_value(), "retained workspace materializes with durable ownership");
			const auto tree = std::filesystem::path{ owned->Workspace.Path };
			// [[BPR-2289]]. Retention keeps borrowing the clone: the workspace
			// copies only what the clone lacks of the head (its commit, tree
			// and new blob), never the history.
			const auto alternatesFile = tree / ".git" / "objects" / "info" / "alternates";
			const auto borrowedLine   = std::filesystem::canonical(clone / ".git" / "objects").string() + "\n";
			require(owned->Workspace.BorrowsHistory && read_text(alternatesFile) == borrowedLine, "a retained workspace keeps borrowing the linked clone's store");
			require(in_pack(tree / ".git") == "3", "a retained workspace's own pack holds only what the clone lacks of the head");
			require(file_inventory(clone) == cloneBefore, "retention writes nothing to the clone");
			require(adapter->inspect_agent_workspace(*owned, cache, { }).has_value() && read_text(alternatesFile) == borrowedLine,
					"a reattach while the clone still lends the head and the base keeps borrowing it");
			write_text(tree / "README.md", "allowed agent edit\n");
			write_text(tree / "untracked-agent-note", "kept across restart\n");
			adapter.reset();
			std::filesystem::rename(clone, root.Path / "clone-moved");
			const auto recovered = git_adapter::recover_installed_agent_workspaces(*registry, neighbourhood);
			require(recovered && recovered->Live == 1U && recovered->Recovered == 0U, "startup preserves unlocked retained ownership");
			adapter               = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
			const auto unrepaired = adapter->inspect_agent_workspace(*owned, root.Path / "not-a-cache.git", { });
			require(!unrepaired && unrepaired.error() == application::git_process_failure::object_unavailable && read_text(alternatesFile) == borrowedLine
						&& !std::filesystem::exists(tree / ".git" / "shallow"),
					"a moved clone with no cache to repair from refuses and leaves the workspace as it was");
			require(adapter->inspect_agent_workspace(*owned, cache, { }).has_value(), "a fresh adapter repairs a workspace whose clone moved, from the review's cache");
			require(!std::filesystem::exists(alternatesFile) && read_text(tree / ".git" / "shallow") == head + "\n" + base + "\n",
					"the repaired workspace holds the head and the base itself, its history ending at them");
			require(adapter->inspect_agent_workspace(*owned, cache, { }).has_value(), "the repaired workspace resumes again with nothing more to copy");
#if defined(Q_OS_MACOS)
			{
				// [[BPR-2118]]. A Mac restart that renumbers the Data volume.
				// The journal and the identities the conversation stored are
				// written back as the previous release wrote them: Version 1,
				// every identity on one mount number that is not the live one.
				// Recovery keeps the workspace live and rewrites the journal as
				// the exact Version 2 record in place; reattach accepts the old
				// stored identities and hands back the durable ones.
				const auto  journal = std::filesystem::path{ owned->LifetimeGuard->Path };
				const auto  current = read_text(journal);
				const auto& file    = owned->LifetimeGuard->FileIdentity;
				const auto& folder  = owned->DirectoryIdentity.Opaque;
				require(file[2] != 0U && folder[1] == file[1] && folder[2] == file[2], "a retained workspace stores the durable volume identity, not the mount number");
				const auto guard   = ::open(journal.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
				const auto durable = bpr::platform::durable_volume_identity::of_descriptor(guard, 1U);
				static_cast<void>(::close(guard));
				require(durable == file, "the stored guard identity is the shared volume UUID helper's");
				struct stat live{ };
				require(::lstat(journal.c_str(), &live) == 0, "observe the journal's live mount");
				const auto mount   = static_cast<std::uint64_t>(live.st_dev) + 4U;
				const auto replace = [](std::string aText, const std::string& aFrom, const std::string& aTo) {
					for (auto at = aText.find(aFrom); at != std::string::npos; at = aText.find(aFrom, at + aTo.size())) {
						aText.replace(at, aFrom.size(), aTo);
					}
					return aText;
				};
				const auto legacyText = replace(replace(current, "," + std::to_string(file[1]) + "," + std::to_string(file[2]) + ",", "," + std::to_string(mount) + ",0,"), "\"Version\":2", "\"Version\":1");
				require(legacyText != current && legacyText.find(std::to_string(file[1])) == std::string::npos, "the fixture rewrites every stored volume");
				write_text(journal, legacyText);
				auto legacy                        = *owned;
				legacy.DirectoryIdentity.Opaque    = { folder[0], mount, 0U, folder[3] };
				legacy.LifetimeGuard->FileIdentity = { file[0], mount, 0U, file[3] };
				adapter.reset();
				const auto remounted = git_adapter::recover_installed_agent_workspaces(*registry, neighbourhood);
				require(remounted && remounted->Live == 1U && remounted->Recovered == 0U, "a remounted retained workspace is recovered as live");
				struct stat rewritten{ };
				require(read_text(journal) == current && ::lstat(journal.c_str(), &rewritten) == 0 && rewritten.st_ino == live.st_ino,
						"the Version 1 journal is rewritten in place as the exact Version 2 record");
				adapter               = make_adapter(std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE }, cacheIsolation, registry);
				const auto reattached = adapter->inspect_agent_workspace(legacy, cache, { });
				require(reattached && reattached->DirectoryIdentity == owned->DirectoryIdentity && reattached->LifetimeGuard == owned->LifetimeGuard,
						"reattach accepts the old stored identities and hands back the journal's durable ones");
				auto otherInode = legacy;
				++otherInode.DirectoryIdentity.Opaque[3];
				require(!adapter->inspect_agent_workspace(otherInode, cache, { }), "a stored identity naming another inode is still refused");
				otherInode = legacy;
				++otherInode.LifetimeGuard->FileIdentity[3];
				require(!adapter->inspect_agent_workspace(otherInode, cache, { }), "a stored guard naming another file is still refused");
			}
#endif
			auto wrongAuthority              = *owned;
			wrongAuthority.Authority.Account = core::github_account_id{ wrongAuthority.Authority.Account.value() + 1U };
			require(!adapter->inspect_agent_workspace(wrongAuthority, cache, { }), "retained source ownership cannot cross account authority even with exact directory identities");
			wrongAuthority                 = *owned;
			wrongAuthority.Authority.Scope = core_identity<core::pull_request_authority_scope_id>(99U);
			require(!adapter->inspect_agent_workspace(wrongAuthority, cache, { }), "retained source ownership checks the original authority fingerprints");

			require(run_fixture_git(tree / ".git", { "cat-file", "-t", base }) == "commit", "base objects survive removal of the lending clone");
			require(read_text(tree / "README.md") == "allowed agent edit\n" && read_text(tree / "untracked-agent-note") == "kept across restart\n", "resume preserves tracked and untracked agent files");
			auto missing         = *owned;
			missing.RequiredBase = oid(std::string(40U, 'f'));
			require(!adapter->inspect_agent_workspace(missing, cache, { }), "missing required base objects refuse even with a valid head");
			require(read_text(tree / "untracked-agent-note") == "kept across restart\n", "refused inspection preserves agent work");
			const auto changedTree = run_fixture_git(tree / ".git", { "write-tree" });
			const auto agentCommit = run_fixture_git(tree / ".git", { "-c", "user.name=Agent fixture", "-c", "user.email=agent@example.invalid", "commit-tree", changedTree, "-p", head }, "agent-owned commit\n");
			write_text(tree / ".git" / "HEAD", agentCommit + "\n");
			require(adapter->inspect_agent_workspace(*owned, cache, { }).has_value() && read_text(tree / ".git" / "HEAD") == agentCommit + "\n",
					"shared workspace preserves an agent's Git commit while retaining the original PR binding");
			write_text(tree / ".git" / "HEAD", "ref: refs/heads/agent-work\n");
			write_text(tree / ".git" / "refs" / "heads" / "agent-work", agentCommit + "\n");
			require(adapter->inspect_agent_workspace(*owned, cache, { }).has_value(), "shared workspace accepts an agent branch without resetting HEAD");
			write_text(tree / ".git" / "HEAD", head + "\n");

			// Exercise the production command with a history-size adversary. A
			// rev-list would emit 65 MiB; the named object check emits four types.
			const auto boundedGit     = make_fake_git_executable(root.Path);
			auto       boundedAdapter = make_adapter(boundedGit, cacheIsolation, registry);
			write_text(boundedGit.parent_path() / "retained-inspection-input", head + "^{commit}\n" + head + "^{tree}\nHEAD^{commit}\nHEAD^{tree}\n" + base + "^{commit}\n" + base + "^{tree}\n");
			require(!owned->Workspace.Shallow && boundedAdapter->inspect_agent_workspace(*owned, cache, { }).has_value(),
					"complete retained inspection never requests history-sized output even when rev-list would overflow 64 MiB");
			const auto probeLog = read_text(cacheIsolation / "invocations.log");
			require(probeLog.find("arg=--batch-check=%(objecttype)\n") != std::string::npos && probeLog.find("arg=rev-list\n") == std::string::npos,
					"retained inspection pins a fixed named-object command, not a history walk");
			for (const auto& entry : std::filesystem::directory_iterator{ tree / ".git" / "objects" / "pack" }) {
				std::filesystem::rename(entry.path(), tree / entry.path().filename());
			}
			for (const auto suffix : { ".pack", ".idx" }) {
				std::filesystem::copy_file(headOnlyPack.string() + "-" + headOnlyHash + suffix, tree / ".git" / "objects" / "pack" / (std::string{ "head-only" } + suffix));
			}
			require(run_fixture_git(tree / ".git", { "cat-file", "-t", head }) == "commit", "missing-tree control retains the head commit");
			auto missingHeadTree = *owned;
			missingHeadTree.RequiredBase.reset();
			const auto missingTree = adapter->inspect_agent_workspace(missingHeadTree, cache, { });
			require(!missingTree && missingTree.error() == application::git_process_failure::object_unavailable,
					"a retained complete workspace with no head root tree refuses even while its commit is present");

			require(!adapter->cleanup_agent_workspace(*owned, { }) && std::filesystem::exists(tree / "untracked-agent-note"),
					"a restarted adapter cannot reclaim retained work through an old in-memory cleanup capability");
			return;
		}
		const auto made = adapter->materialize_agent_workspace(request(1U, clone), { });
		require(made.has_value() && made->Workspace.BorrowsHistory, "a workspace borrows the linked clone's history");
		require(file_inventory(cache) == cacheBefore, "workspace pack copying leaves the source cache unchanged");
		const auto workspace = std::filesystem::path{ made->Workspace.Path };
		require(read_text(workspace / ".git" / "objects" / "info" / "alternates") == std::filesystem::canonical(clone / ".git" / "objects").string() + "\n",
				"its one alternates line names the clone's objects");
		require(read_text(workspace / "README.md") == "the head's readme\n", "the workspace holds the head's files");
		require(run_fixture_git(workspace / ".git", { "rev-list", "--count", "HEAD" }) == "2", "the head's history reaches the base through the clone");
		require(in_pack(workspace / ".git") == "3", "only the head's commit, tree and new blob are copied: the base's objects are the clone's");
		require(!std::filesystem::exists(workspace / ".git" / "shallow"), "a complete review's borrowed workspace is not shallow");
		require(read_text(workspace / ".git" / "config").find("[remote") == std::string::npos, "the workspace has no remote to push to");
		const auto cloneAfter = file_inventory(clone);
		report_inventory_changes(cloneBefore, cloneAfter, "materialization");
		require(cloneAfter == cloneBefore, "nothing is written to the reviewer's clone");
		require(adapter->cleanup_agent_workspace(*made, { }).has_value() && !std::filesystem::exists(workspace), "the borrowed workspace cleans up normally");
		require(file_inventory(cache) == cacheBefore, "workspace cleanup leaves the source cache unchanged");
		const auto cloneCleaned = file_inventory(clone);
		report_inventory_changes(cloneBefore, cloneCleaned, "cleanup");
		require(cloneCleaned == cloneBefore, "cleanup leaves the clone as it was");
		if (aInventoryControl) {
			std::cout << "GIT_CLONE_INVENTORY_CONTROL handle_equal_across_materialization_and_cleanup=1\n";
			const auto negative = root.Path / "inventory-negative";
			std::filesystem::create_directory(negative);
			const auto file = negative / "original";
			write_text(file, "a");
			const auto originalTime = std::filesystem::last_write_time(file);
			const auto beforeWrite  = file_inventory(negative, inventory_reader::current_handle);
			write_text(file, "longer");
			std::filesystem::last_write_time(file, originalTime);
			require(file_inventory(negative, inventory_reader::current_handle) != beforeWrite, "current inventory detects a size write even with the original timestamp");
			write_text(file, "a");
			std::filesystem::last_write_time(file, originalTime - std::chrono::hours{ 1 });
			require(file_inventory(negative, inventory_reader::current_handle) != beforeWrite, "current inventory detects a timestamp write at the original size");
			const auto beforeAdd = file_inventory(negative, inventory_reader::current_handle);
			write_text(negative / "added", "added");
			require(file_inventory(negative, inventory_reader::current_handle) != beforeAdd, "current inventory detects an added entry");
			std::cout << "GIT_CLONE_INVENTORY_CONTROL size_write_detected=1 timestamp_write_detected=1 added_name_detected=1\n";
		}

		// [[BPR-1772]]. Asked for the clone's head only, a clone without it
		// is refused as missing the object, with nothing copied from the cache.
		auto cloneOnly                          = request(5U, clone);
		cloneOnly.Materialization.HeadFromClone = true;
		const auto lacking                      = adapter->materialize_agent_workspace(cloneOnly, { });
		require(!lacking.has_value() && lacking.error() == application::git_process_failure::object_unavailable,
				"a clone-only workspace from a clone without the head is refused as an unavailable object");
		require(std::filesystem::is_empty(workspaceParent.Path), "and leaves no workspace behind");
		require(file_inventory(clone) == cloneBefore, "and writes nothing to the clone");

		// The clone already holds the head: nothing is copied at all.
		static_cast<void>(run_fixture_git(cache, { "pack-objects", "--revs", (clone / ".git" / "objects" / "pack" / "pack").string() }, head + "\n"));
		const auto again = adapter->materialize_agent_workspace(request(2U, clone), { });
		require(again.has_value() && in_pack(std::filesystem::path{ again->Workspace.Path } / ".git") == "0", "a clone that holds the head gives the whole workspace");
		require(read_text(std::filesystem::path{ again->Workspace.Path } / "README.md") == "the head's readme\n", "and its files are checked out from the clone's objects");
		require(adapter->cleanup_agent_workspace(*again, { }).has_value(), "and it cleans up");

		cloneOnly.Materialization.Session.Id = core::agent_session_id{ 6U };
		const auto lent                      = adapter->materialize_agent_workspace(cloneOnly, { });
		require(lent.has_value() && lent->Workspace.BorrowsHistory && !lent->Workspace.Shallow && in_pack(std::filesystem::path{ lent->Workspace.Path } / ".git") == "0",
				"a clone-only workspace from a clone that holds the head copies nothing and is complete ([[BPR-1772]])");
		require(read_text(std::filesystem::path{ lent->Workspace.Path } / "README.md") == "the head's readme\n", "and checks the head's files out of the clone");
		require(adapter->cleanup_agent_workspace(*lent, { }).has_value(), "and it cleans up");

		const auto notClone = root.Path / "not-a-clone";
		std::filesystem::create_directories(notClone);
		const auto refused = adapter->materialize_agent_workspace(request(3U, notClone), { });
		require(!refused.has_value(), "a folder that is not a clone is refused");
		require(std::filesystem::is_empty(workspaceParent.Path), "and leaves no workspace behind");

		const auto cacheBeforePlain = file_inventory(cache);
		const auto plain            = adapter->materialize_agent_workspace(request(4U, std::nullopt), { });
		require(plain.has_value() && !plain->Workspace.BorrowsHistory && !std::filesystem::exists(std::filesystem::path{ plain->Workspace.Path } / ".git" / "objects" / "info" / "alternates"),
				"without a clone the workspace is the private copy, as before");
		require(!plain->Workspace.Shallow && run_fixture_git(std::filesystem::path{ plain->Workspace.Path } / ".git", { "cat-file", "-t", base }) == "commit",
				"and holds the base, so the brief's diff against it works ([[BPR-1752]])");
		require(adapter->cleanup_agent_workspace(*plain, { }).has_value(), "and it cleans up");
		require(file_inventory(cache) == cacheBeforePlain, "the private copy and cleanup read the special-path cache without changing it");
	}

	auto run_fsck_severity_contract() -> void
	{
		const std::filesystem::path fixtures{ BPR_FSCK_SEVERITY_FIXTURE_ROOT };
		const auto                  refused = read_text(fixtures / "error-class.pack");
		// Both classes Git's own defaults call acceptable. The warning class
		// exited 128 before BPR-0880; the information class exited 0 but wrote
		// a `warning:` line, which this adapter reads as malformed output, so
		// it dead-ended just as completely.
		const std::array<std::pair<std::string, std::string>, 2U> accepted{ {
			{ read_text(fixtures / "warning-class.pack"),
			  "ab5b0be4ad29df83374b6d75335d7fcadb295a00" },
			{ read_text(fixtures / "information-class.pack"),
			  "e4b2c53b9d045fb126a1c1760f8f83aa6ca22e9b" },
		} };
		require(
			!refused.empty()
				&& std::ranges::none_of(
					accepted,
					[](const auto& aPack) { return aPack.first.empty(); }),
			"the committed fsck-severity packs are readable");

		const auto refusedPack = object<application::git_pack_id>(
			"14222642622265351fd047f0c72eabc0c03f24e6",
			application::git_hash_algorithm::sha1);

		// Each row gets its own repository and operation so that a refusal
		// cannot be read as a consequence of an earlier import.
		const auto attempt = [&](
								 application::git_process_port&  aDapter,
								 const std::filesystem::path&    aRepository,
								 const std::uint8_t              aOperation,
								 const std::string&              aPack,
								 const application::git_pack_id& aExpected,
								 const bool                      aSparse) {
			const auto operation = make_operation(aOperation);
			initialize_repository(
				aDapter,
				aRepository,
				application::git_hash_algorithm::sha1);
			write_spool(
				aDapter,
				operation,
				std::as_bytes(std::span{ aPack }));
			const application::git_index_pack_request request{
				.Repository        = aRepository,
				.Operation         = operation,
				.SpoolBytes        = aPack.size(),
				.MaximumInputBytes = aPack.size(),
				.ExpectedPack      = aExpected,
			};
			return aSparse
				? aDapter.index_sparse_pack(request, { })
				: aDapter.index_pack(request, { });
		};

		for (const auto sparse : { false, true }) {
			// (a) The strict path and (b) the sparse path each import both
			// classes Git accepts. A zero-padded file mode is the warning
			// class the report reproduced; a symlinked `.gitignore` is the
			// information class it did not notice. Before BPR-0880 the first
			// died with `fatal: fsck error in packed object` and the second was
			// refused as malformed output for the `warning:` line it wrote. A
			// successful return here proves standard error stayed empty,
			// because an accepted exit that wrote to it would still be refused.
			temporary_root root{
				sparse ? "git-fsck-accepted-sparse" : "git-fsck-accepted-strict"
			};
			auto adapter = make_adapter(
				std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE },
				root.Path);
			const auto installation = adapter->installation();
			// `--fsck-objects=<msg-id>=<severity>` arrived in Git 2.44. An
			// older installation keeps the bare option, so its sparse path
			// stays exactly as strict as it is today rather than being handed
			// an argument it would reject outright.
			const auto policyReachesGit = !sparse
				|| installation.VersionMajor > 2U
				|| (installation.VersionMajor == 2U
					&& installation.VersionMinor >= 44U);
			auto digit     = static_cast<char>(sparse ? '5' : '4');
			auto operation = static_cast<std::uint8_t>(sparse ? 0x55U : 0x44U);
			for (const auto& [pack, identity] : accepted) {
				const auto expected = object<application::git_pack_id>(
					identity,
					application::git_hash_algorithm::sha1);
				const auto repository = repository_path(root.Path, digit);
				const auto indexed    = attempt(
					*adapter,
					repository,
					operation,
					pack,
					expected,
					sparse);
				++digit;
				++operation;
				if (!policyReachesGit) {
					// Exactly today's behaviour, by class: the warning dies
					// inside Git and is named, the information finding is
					// accepted by Git and refused here for the line it wrote.
					require(
						!indexed.has_value()
							&& indexed.error()
								== (identity == accepted.front().second
										? application::git_process_failure::unsupported_object
										: application::git_process_failure::malformed_output),
						"a sparse path older than Git 2.44 refuses exactly as it does today");
					continue;
				}
				require(
					indexed.has_value() && indexed->Pack == expected,
					sparse
						? "the sparse path imports what Git's own fsck accepts"
						: "the strict path imports what Git's own fsck accepts");
				require(
					std::filesystem::is_regular_file(
						repository / "objects" / "pack"
						/ ("pack-" + identity + ".idx")),
					"the accepted import installs a matching pack index");
				require(
					index_pack_residue(repository / "objects" / "pack") == 0U,
					"the accepted import leaves no temporary file");
			}
		}

		{
			// (c) An error-class object is still refused, on both paths, and
			// the refusal names the class instead of reporting that some Git
			// command exited nonzero.
			temporary_root root{ "git-fsck-error" };
			auto           adapter = make_adapter(
				std::filesystem::path{ BPR_TEST_GIT_EXECUTABLE },
				root.Path);
			for (const auto sparse : { false, true }) {
				const auto repository = repository_path(
					root.Path,
					sparse ? '7' : '6');
				const auto indexed = attempt(
					*adapter,
					repository,
					sparse ? 0x77U : 0x66U,
					refused,
					refusedPack,
					sparse);
				require(
					!indexed.has_value(),
					"an error-class fsck object is still refused");
				require(
					indexed.error()
						== application::git_process_failure::unsupported_object,
					"the refusal is an unsupported object, not a bare process failure");
				require(
					indexed.error().Detail == "duplicateEntries",
					"the refusal names the exact fsck message class");
				// [[BPR-0880]]. No residue claim here, deliberately. Removing
				// Git's `tmp_pack_XXXXXX` after a refusal is the *cache's*
				// guarantee, not this layer's: `installed_git_cache.cpp` owns
				// the exact removal ([[BPR-0851]]) and
				// `git_cache_contract_tests.cpp` pins it on the refused strict
				// import. Asserting it here passed on Git 2.53 and failed on
				// Apple Git 2.50.1, which leaves the temporary behind on an
				// error-class refusal exactly as this card's original
				// reproduction recorded -- so the assertion was reading a Git
				// version difference as a product promise. What this layer does
				// promise is the refusal itself, which the three requirements
				// above pin.
			}
		}
	}

#if defined(_WIN32)
	/// \brief Counts every process this test process creates from now on.
	///
	/// \details This process joins a job of its own, which allows no breakaway,
	/// so every process it creates afterwards is born in that job, and the job's
	/// accounting counts it even after it has exited. A process cannot leave a
	/// job, so the one row that needs this runs last.
	class created_processes final
	{
	public:
		created_processes()
			: Job{ ::CreateJobObjectW(nullptr, nullptr) }
		{
			require(Job != nullptr, "create the process-creation accounting job");
			require(
				::AssignProcessToJobObject(Job, ::GetCurrentProcess()) != FALSE,
				"this test process joins its accounting job");
		}
		created_processes(const created_processes&)                    = delete;
		auto operator=(const created_processes&) -> created_processes& = delete;
		~created_processes()
		{
			static_cast<void>(::CloseHandle(Job));
		}

		[[nodiscard]] auto total() const -> DWORD
		{
			JOBOBJECT_BASIC_ACCOUNTING_INFORMATION accounting{ };
			require(
				::QueryInformationJobObject(Job, JobObjectBasicAccountingInformation, &accounting, sizeof(accounting), nullptr) != FALSE,
				"read the process-creation accounting job");
			return accounting.TotalProcesses;
		}

	private:
		HANDLE Job = nullptr;
	};

	[[nodiscard]] auto fake_invocation_count(const std::filesystem::path& aRoot) -> std::size_t
	{
		const auto log   = read_text(aRoot / "invocations.log");
		auto       count = std::size_t{ 0U };
		for (auto offset = log.find("BEGIN\n"); offset != std::string::npos; offset = log.find("BEGIN\n", offset + 1U)) {
			++count;
		}
		return count;
	}

	// [[BPR-1115]]. An unguarded Git inherits its three standard handles and
	// nothing else. The parent holds a C runtime stream on a file, which the C
	// runtime makes inheritable, while it starts Git; the stream then closes,
	// and while that Git still runs the parent opens the file with no sharing
	// at all. A Git that inherited the stream's handle would still hold the
	// file, and the open would be refused with ERROR_SHARING_VIOLATION, which
	// is what [[BPR-1104]] found on a pack spool. The Git is the contract's fake
	// (this executable), blocked in index-pack, because a real Git never stays
	// alive on the adapter's closed input long enough to look.
	auto run_windows_inherited_handle_contract() -> void
	{
		temporary_root root{ "git-inherited-handle" };
		const auto     fakeGitPath = make_fake_git_executable(root.Path);
		auto           adapter     = make_adapter(fakeGitPath, root.Path);
		const auto     repository  = repository_path(root.Path, '5');
		initialize_repository(*adapter, repository, application::git_hash_algorithm::sha1);
		const auto operation = make_operation(0x55U);
		write_spool(*adapter, operation, std::as_bytes(std::span{ std::string_view{ "BPR_BLOCK" } }));

		const auto held = root.Path / "held-by-the-parent.bin";
		write_text(held, "held by the parent while Git starts");
		auto stream = std::make_optional<std::ifstream>(held, std::ios::binary);
		require(stream->is_open(), "the parent holds a C runtime stream on the file");

		using index_result = application::git_process_result<application::git_index_pack_success>;
		std::stop_source            cancellation;
		std::atomic_bool            returned{ false };
		std::optional<index_result> blocked;
		std::thread                 call{ [&] {
			blocked = adapter->index_pack(
				{
					.Repository        = repository,
					.Operation         = operation,
					.SpoolBytes        = 9U,
					.MaximumInputBytes = 9U,
					.ExpectedPack      = object<application::git_pack_id>(sha1_pack_hex, application::git_hash_algorithm::sha1),
				},
				cancellation.get_token());
			returned.store(true);
		} };
		const auto started  = root.Path / "block-started";
		const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{ 15 };
		while (!std::filesystem::exists(started) && !returned.load() && std::chrono::steady_clock::now() < deadline) {
			std::this_thread::sleep_for(std::chrono::milliseconds{ 20 });
		}
		const auto running = std::filesystem::exists(started) && !returned.load();
		stream.reset();

		const auto exclusive = ::CreateFileW(held.c_str(), GENERIC_READ, 0U, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		const auto error     = exclusive == INVALID_HANDLE_VALUE ? ::GetLastError() : DWORD{ ERROR_SUCCESS };
		const auto stillRan  = !returned.load();
		if (exclusive != INVALID_HANDLE_VALUE) {
			static_cast<void>(::CloseHandle(exclusive));
		}
		cancellation.request_stop();
		call.join();
		require(running, "the unguarded fake Git is running, blocked in index-pack");
		require(stillRan, "the exclusive open is made while that Git still runs");
		require(
			error == ERROR_SUCCESS,
			"the parent opens the file with no sharing while Git runs: Git inherited none of the "
			"parent's handles (a refusal is error "
				+ std::to_string(error) + ", and 32 is ERROR_SHARING_VIOLATION)");
		require(
			blocked.has_value() && !blocked->has_value()
				&& blocked->error() == application::git_process_failure::cancelled,
			"the blocked Git is cancelled");
		std::cout << "BPR-1115 inherited handle: the parent opened its file with no sharing while the unguarded Git ran\n";
	}

	// [[BPR-1115]]. A launch whose handle list cannot be built is refused by
	// process creation itself: nothing is created, so no Git runs, and the
	// request fails as `process_start`. The fault seam withholds the standard
	// error handle, as a null standard handle would. The job's accounting shows
	// that no process was created at all, not that one was created and killed,
	// and the fake Git's invocation log shows that it never ran. The same
	// request without the seam creates a process and succeeds, so the count
	// can see a launch.
	auto run_windows_refused_launch_contract() -> void
	{
		temporary_root root{ "git-refused-launch" };
		const auto     fakeGitPath = make_fake_git_executable(root.Path);
		auto           adapter     = make_adapter(fakeGitPath, root.Path);
		const auto     repository  = repository_path(root.Path, '6');
		initialize_repository(*adapter, repository, application::git_hash_algorithm::sha1);
		const auto operation = make_operation(0x66U);

		const created_processes created;
		const auto              marker = root.Path / "inject-standard-handle-list-failure";
		write_text(marker, "withhold standard error");
		const auto invocationsBefore = fake_invocation_count(root.Path);
		const auto createdBefore     = created.total();
		const auto refused           = fake_index_request(*adapter, repository, operation, "BPR_REFUSED_LAUNCH");
		const auto createdRefused    = created.total() - createdBefore;
		const auto invocationsAfter  = fake_invocation_count(root.Path);
		require(
			!refused.has_value() && refused.error() == application::git_process_failure::process_start,
			"a launch refused for its handle list fails as process_start");
		require(
			createdRefused == 0U,
			"a launch refused for its handle list creates no process at all (created "
				+ std::to_string(createdRefused) + ")");
		require(invocationsAfter == invocationsBefore, "the refused Git never ran");

		require(std::filesystem::remove(marker), "remove the handle-list fault marker");
		const auto createdAcceptedBefore = created.total();
		const auto accepted              = fake_index_request(*adapter, repository, operation, "BPR_ACCEPTED_LAUNCH");
		const auto createdAccepted       = created.total() - createdAcceptedBefore;
		require(accepted.has_value(), "the same launch with its handle list succeeds");
		require(createdAccepted >= 1U, "the accounting job counts the launch it allowed");
		require(fake_invocation_count(root.Path) > invocationsAfter, "the allowed Git ran");
		std::cout << "BPR-1115 refused launch: process_start, " << createdRefused << " processes created; the allowed launch created "
				  << createdAccepted << '\n';
	}

	// [[BPR-1265]]. A Git that finishes before its launcher checks the job is
	// still a successful run. The seam holds the launcher for a second after the
	// start, so the fake Git has exited before the check. Assigning the child
	// to the job after the start, as before, failed exactly then
	// (`ERROR_ACCESS_DENIED` on an exited process) and the request came back as
	// `process_start`; with the job named at creation the child was in it all
	// along. The accounting job shows the launch was created, once.
	auto run_windows_finished_before_job_check_contract() -> void
	{
		temporary_root root{ "git-finished-before-job-check" };
		const auto     fakeGitPath = make_fake_git_executable(root.Path);
		auto           adapter     = make_adapter(fakeGitPath, root.Path);

		// `git init` reads no input, so the fake Git exits at once and is gone
		// well before the delayed check.
		const created_processes created;
		const auto              marker = root.Path / "inject-delay-before-job-check";
		write_text(marker, "check the job after the child has exited");
		const auto createdBefore = created.total();
		const auto finished      = adapter->initialize_bare_repository(
			{ .Repository = repository_path(root.Path, '7'), .Algorithm = application::git_hash_algorithm::sha1 }, { });
		const auto createdNow = created.total() - createdBefore;
		require(std::filesystem::remove(marker), "remove the job-check delay marker");
		require(finished.has_value(), "a Git that finished before the job check succeeds");
		require(createdNow >= 1U, "the launch was created");
		std::cout << "BPR-1265 finished before the job check: succeeded, " << createdNow << " processes created" << std::endl;
	}
#endif
}

auto main(int argc, char** argv) -> int
try {
#if defined(_WIN32)
	// As the fake Git this executable writes what Git writes: bytes with
	// `\n`, not the `\r\n` the CRT's text mode would substitute (BPR-0437).
	static_cast<void>(::_setmode(::_fileno(stdin), _O_BINARY));
	static_cast<void>(::_setmode(::_fileno(stdout), _O_BINARY));
	static_cast<void>(::_setmode(::_fileno(stderr), _O_BINARY));
#endif
	const auto executablePath = argc > 0
		? std::filesystem::absolute(argv[0])
		: std::filesystem::path{ };
	if (
		argc > 0
		&& executablePath.stem() == "git") {
		QStringList arguments;
		for (int index = 1; index < argc; ++index) {
			arguments.push_back(QString::fromUtf8(argv[index]));
		}
		return fake_git(arguments, executablePath);
	}
	QCoreApplication application{ argc, argv };

	if (argc == 2 && std::string_view{ argv[1] } == "--borrowed-history-inventory-control") {
		run_borrowed_history_workspace_contract(true);
		std::cout << "GIT_BORROWED_HISTORY_INVENTORY_CONTROL_OK\n";
		return 0;
	}
	if (argc == 2 && std::string_view{ argv[1] } == "--workspace-move") {
#ifdef BPR_AGENT_SUPERVISOR_EXECUTABLE
		run_workspace_move_contract();
		std::cout << "GIT_WORKSPACE_MOVE_OK\n";
		return 0;
#else
		return 2;
#endif
	}
	if (argc == 2 && std::string_view{ argv[1] } == "--workspace-git-isolation") {
#if defined(BPR_AGENT_SUPERVISOR_EXECUTABLE) && defined(Q_OS_UNIX)
		run_workspace_git_isolation_contract();
		std::cout << "GIT_WORKSPACE_ISOLATION_OK\n";
		return 0;
#else
		return 2;
#endif
	}
	if (argc == 2 && std::string_view{ argv[1] } == "--native-retained-workspace") {
#ifdef BPR_AGENT_SUPERVISOR_EXECUTABLE
		run_borrowed_history_workspace_contract(false, true);
		std::cout << "GIT_NATIVE_RETAINED_WORKSPACE_OK\n";
		return 0;
#else
		return 2;
#endif
	}

	run_real_git_contract();
	run_comparison_base_contract();
	run_merge_check_contract();
	run_commit_inspection_batch_contract();
	run_comparison_parser_contract();
	run_connectivity_contract();
	run_changed_catalogue_parser_contract();
	run_rename_parser_contract();
	run_real_hostile_canary_contract();
	run_hostile_process_contract();
	run_capability_probe_cleanup_contract();
	run_factory_cancellation_contract();
	run_admission_reuse_contract();
	run_input_validation_contract();
	run_isolation_symlink_contract();
	run_isolation_policy_file_contract();
	run_agent_workspace_parent_cleanup_contract();
	run_process_error_detail_contract();
	run_fsck_severity_contract();
	run_sparse_special_blob_contract();
	run_sparse_agent_workspace_contract();
	run_borrowed_history_workspace_contract();
#ifdef BPR_AGENT_SUPERVISOR_EXECUTABLE
	run_borrowed_history_workspace_contract(false, true);
	run_incomplete_clone_history_workspace_contract();
	run_workspace_move_contract();
	#if defined(Q_OS_UNIX)
	run_workspace_git_isolation_contract();
	#endif
	run_linked_clone_checkout_contract();
	#if defined(Q_OS_MACOS)
	run_linked_clone_unicode_contract();
	#endif
#endif
#if defined(_WIN32)
	run_windows_inherited_handle_contract();
	// Last: it moves this process into an accounting job it cannot leave.
	run_windows_refused_launch_contract();
	run_windows_finished_before_job_check_contract();
#endif
	std::cout << "Git process contract passed\n";
	return 0;
} catch (...) {
	return bpr::tests::failing_exit();
}
