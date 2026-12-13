#include "bpr/adapters/git/installed_git_process.hpp"
#include "bpr/adapters/git/agent_workspace_ownership.hpp"
#include "bpr/adapters/git/installed_git_publication.hpp"
#include "bpr/adapters/process_support/process_supervision.hpp"
#include "bpr/core/operation_diagnosis.hpp"
#include "bpr/core/review_skill.hpp"
#include "bpr/core/workspace_git_isolation.hpp"
#include "bpr/platform/windows_sharing_retry.hpp"
#include "git_process_output.hpp"
#include <glaze/json.hpp>

#include <QByteArray>
#include <QCoreApplication>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

#if defined(Q_OS_UNIX)
	#include <csignal>
	#include <fcntl.h>
	#include <sys/file.h>
	#include <sys/socket.h>
	#include <sys/stat.h>
	#include <sys/types.h>
	#include <unistd.h>

	#include "bpr/platform/durable_volume_identity.hpp"
	#include "bpr/platform/unix_descriptor_sweep.hpp"
#endif

#if defined(Q_OS_MACOS)
	#include <stdio.h>
	#include <sys/clonefile.h>
#endif

#if defined(Q_OS_LINUX)
	#include <linux/fs.h>
	#include <sys/syscall.h>
#endif

#if defined(Q_OS_WIN)
	#include <qt_windows.h>
	#include <sddl.h>

	#include "bpr/adapters/agent/windows_workspace_guard.hpp"
	#include "bpr/platform/windows_kill_on_close_job.hpp"
	#include "bpr/platform/windows_standard_handles.hpp"
#endif

namespace bpr::adapters::git {
	class installed_workspace_owners
	{
	public:
		std::mutex                                                                                                                 Mutex;
		std::map<std::string, std::pair<application::owned_agent_workspace, std::unique_ptr<installed_agent_workspace_ownership>>> Owners;
	};

	auto make_installed_workspace_owners() -> std::shared_ptr<installed_workspace_owners>
	{
		return std::make_shared<installed_workspace_owners>();
	}

	namespace {
		using application::git_ancestry;
		using application::git_commit_id;
		using application::git_hash_algorithm;
		using application::git_pack_id;
		using application::git_process_error;
		using application::git_process_failure;
		using application::git_process_result;
		using application::git_tree_id;
		using clock = process_support::supervision_clock;
		using process_support::kill_process_group;
		using process_support::process_stream;
		using process_support::resolve_process_group;
		using process_support::wait_milliseconds;
		using process_support::wait_slice;

		inline constexpr auto             process_timeout             = std::chrono::seconds{ 30 };
		inline constexpr auto             pack_process_timeout        = std::chrono::minutes{ 5 };
		inline constexpr auto             reap_timeout                = std::chrono::seconds{ 2 };
		inline constexpr auto             start_timeout               = std::chrono::seconds{ 5 };
		inline constexpr std::size_t      standard_output_limit       = 1024U;
		inline constexpr std::size_t      standard_error_limit        = 16U * 1024U;
		inline constexpr std::size_t      input_chunk_bytes           = 16U * 1024U;
		inline constexpr std::uint64_t    maximum_pack_index_bytes    = 4ULL * 1024ULL * 1024ULL * 1024ULL;
		inline constexpr qint64           maximum_pending_input_bytes = 64 * 1024;
		inline constexpr std::string_view transaction_success         = "start: ok\nprepare: ok\ncommit: ok\n";
		/// [[BPR-2321]]. The most `clonefile` calls a seed from the linked
		/// clone may make; it also makes no more than half the head's files.
		/// One call per file took 3.0 s for 22,000 files ([[BPR-2294]]),
		/// against a full `checkout-index` of 1.6-2.2 s per 20,000 on that
		/// fixture and 15.2 s for 79,739 on the owner's repository: past half
		/// the files, checking every file out is no slower.
		inline constexpr std::size_t maximum_seed_clone_calls = 50000U;

		struct process_success
		{
			int         ExitCode = 0;
			std::string StandardOutput;
		};

		using process_result = std::expected<process_success, git_process_error>;

		struct memory_input
		{
			std::string Bytes;
		};

		struct file_input
		{
			std::filesystem::path Path;
			std::uint64_t         Bytes = 0U;
		};

		using process_input = std::variant<memory_input, file_input>;

		// Turns a non-zero exit's retained standard output into fixed,
		// secret-free text for the failure detail (BPR-0852). Null keeps
		// standard output out of the detail.
		using failed_output_summarizer = std::string (*)(std::string_view);

		struct process_request
		{
			std::vector<std::string>                                   Arguments;
			process_input                                              Input                 = memory_input{ };
			std::chrono::milliseconds                                  Timeout               = process_timeout;
			std::size_t                                                StandardOutputLimit   = standard_output_limit;
			bool                                                       AllowExitOne          = false;
			failed_output_summarizer                                   SummarizeFailedOutput = nullptr;
			std::optional<application::agent_workspace_lifetime_guard> WorkspaceGuard;
			/// Variables added to the fixed environment for this one command.
			/// Publication and workspace copying set only their closed lists.
			std::vector<std::pair<std::string, std::string>> Environment;
			/// An accepted exit may also write to standard error: Git's
			/// "invalid object" notes for a partial-history workspace's absent
			/// blobs, which its exit status already judged.
			bool AllowStandardError = false;
		};

		[[nodiscard]] auto path_text(
			const std::filesystem::path& aPath) -> std::string
		{
#if defined(Q_OS_WIN)
			const auto native = aPath.u8string();
			return {
				reinterpret_cast<const char*>(native.data()),
				native.size()
			};
#else
			return aPath.string();
#endif
		}

		/// [[BPR-1940]]. One alternate, including separators and control bytes.
		[[nodiscard]] auto quoted_object_alternate(const std::filesystem::path& aObjects) -> std::string
		{
			auto quoted = std::string{ "\"" };
			for (const auto character : path_text(aObjects)) {
				const auto byte = static_cast<unsigned int>(static_cast<unsigned char>(character));
				if (character == '\\' || character == '"') {
					quoted.push_back('\\');
					quoted.push_back(character);
				} else if (byte < 0x20U || byte == 0x7fU) {
					quoted.push_back('\\');
					quoted.push_back("01234567"[(byte >> 6U) & 7U]);
					quoted.push_back("01234567"[(byte >> 3U) & 7U]);
					quoted.push_back("01234567"[byte & 7U]);
				} else {
					quoted.push_back(character);
				}
			}
			quoted.push_back('"');
			return quoted;
		}

		// The exec-path reply's wire encoding is UTF-8, matching path_text's
		// re-encoding of the handshake expectation. Decoding the reply with the
		// narrow native constructor instead would make both probes disagree
		// about any non-ASCII path under a non-UTF-8 Windows code page, so no
		// consistent child reply could pass the handshake (BPR-0476). On POSIX
		// the u8 constructor preserves the reply bytes exactly.
		[[nodiscard]] auto path_from_text(
			const std::string_view aText) -> std::filesystem::path
		{
			return std::filesystem::path{
				std::u8string{
					reinterpret_cast<const char8_t*>(aText.data()),
					aText.size() }
			};
		}

		[[nodiscard]] auto decode_text(
			const std::string_view aValue,
			QString&               aDecoded) -> bool
		{
			if (
				aValue.size()
				> static_cast<std::size_t>(
					std::numeric_limits<qsizetype>::max())) {
				return false;
			}
			aDecoded = QString::fromUtf8(
				aValue.data(),
				static_cast<qsizetype>(aValue.size()));
			const auto encoded = aDecoded.toUtf8();
			return static_cast<std::size_t>(encoded.size()) == aValue.size()
				&& std::equal(
					   aValue.begin(),
					   aValue.end(),
					   encoded.constData());
		}

		[[nodiscard]] auto canonical_existing(
			const std::filesystem::path& aPath)
			-> std::optional<std::filesystem::path>
		{
			std::error_code error;
			if (aPath.empty() || !aPath.is_absolute()) {
				return std::nullopt;
			}
			auto canonical = std::filesystem::canonical(aPath, error);
			if (error || canonical != aPath.lexically_normal()) {
				return std::nullopt;
			}
			return canonical;
		}

		[[nodiscard]] auto resolve_canonical_existing(
			const std::filesystem::path& aPath)
			-> std::optional<std::filesystem::path>
		{
			std::error_code error;
			if (aPath.empty() || !aPath.is_absolute()) {
				return std::nullopt;
			}
			const auto canonical = std::filesystem::canonical(aPath, error);
			return error
				? std::nullopt
				: std::optional<std::filesystem::path>{ canonical };
		}

		/// \brief The objects folder a checkout's Git directory uses, followed
		/// through a `.git` file and `commondir` as Git follows them, or nothing.
		/// \details One path that the alternates list can carry as a single
		/// entry: no separator, quote or line break. Shared by publication,
		/// which reads a chosen checkout's objects, and by an agent workspace
		/// that borrows a linked clone's history ([[BPR-1751]]).
		[[nodiscard]] auto checkout_objects(const std::string& aCheckout) -> std::optional<std::filesystem::path>
		{
			const auto root = resolve_canonical_existing(path_from_text(aCheckout));
			if (!root) {
				return std::nullopt;
			}
			const auto smallText = [](const std::filesystem::path& aPath) -> std::optional<std::string> {
				std::error_code error;
				if (!std::filesystem::is_regular_file(aPath, error) || error || std::filesystem::file_size(aPath, error) > 4096U || error) {
					return std::nullopt;
				}
				std::ifstream input{ aPath, std::ios::binary };
				auto          text = std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
				while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
					text.pop_back();
				}
				return input.bad() ? std::nullopt : std::optional{ std::move(text) };
			};
			const auto relative = [](const std::filesystem::path& aBase, const std::string& aText) {
				const auto path = path_from_text(aText);
				return path.is_absolute() ? path : aBase / path;
			};
			std::error_code error;
			auto            gitDirectory = *root / ".git";
			if (std::filesystem::is_regular_file(gitDirectory, error) && !error) {
				const auto pointer = smallText(gitDirectory);
				if (!pointer || !pointer->starts_with("gitdir: ")) {
					return std::nullopt;
				}
				gitDirectory = relative(*root, pointer->substr(8U));
			}
			auto common = resolve_canonical_existing(gitDirectory);
			if (!common) {
				return std::nullopt;
			}
			if (const auto shared = smallText(*common / "commondir")) {
				common = resolve_canonical_existing(relative(*common, *shared));
				if (!common) {
					return std::nullopt;
				}
			}
			auto objects = resolve_canonical_existing(*common / "objects");
			if (!objects || !std::filesystem::is_directory(*objects, error) || error) {
				return std::nullopt;
			}
			// The alternates list is separator-delimited; a quoted or
			// multi-entry form is never produced.
			const auto text = path_text(*objects);
#if defined(Q_OS_WIN)
			constexpr auto separator = ';';
#else
			constexpr auto separator = ':';
#endif
			if (text.find(separator) != std::string::npos || text.find_first_of("\"\n\r") != std::string::npos) {
				return std::nullopt;
			}
			return objects;
		}

		[[nodiscard]] auto private_directory(
			const std::filesystem::path& aPath) -> bool
		{
			std::error_code error;
			const auto      status = std::filesystem::symlink_status(aPath, error);
			if (
				error || status.type() != std::filesystem::file_type::directory
				|| std::filesystem::is_symlink(status)
				|| canonical_existing(aPath) != aPath) {
				return false;
			}
#if defined(Q_OS_UNIX)
			struct stat information{ };
			if (::lstat(aPath.c_str(), &information) != 0) {
				return false;
			}
			return S_ISDIR(information.st_mode)
				&& information.st_uid == ::geteuid()
				&& (information.st_mode & static_cast<mode_t>(S_IRWXG | S_IRWXO)) == 0;
#else
	#if defined(Q_OS_WIN)
			const auto attributes = GetFileAttributesW(aPath.c_str());
			return attributes != INVALID_FILE_ATTRIBUTES
				&& (attributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0U;
	#else
			return true;
	#endif
#endif
		}

		[[nodiscard]] auto empty_private_directory(
			const std::filesystem::path& aPath) -> bool
		{
			if (!private_directory(aPath)) {
				return false;
			}
			std::error_code error;
			return std::filesystem::is_empty(aPath, error) && !error;
		}

		[[nodiscard]] auto private_regular_file(
			const std::filesystem::path& aPath) -> bool
		{
			std::error_code error;
			const auto      status = std::filesystem::symlink_status(aPath, error);
			if (
				error
				|| status.type() != std::filesystem::file_type::regular
				|| std::filesystem::is_symlink(status)
				|| canonical_existing(aPath) != aPath) {
				return false;
			}
#if defined(Q_OS_UNIX)
			struct stat information{ };
			if (::lstat(aPath.c_str(), &information) != 0) {
				return false;
			}
			return S_ISREG(information.st_mode)
				&& information.st_uid == ::geteuid()
				&& (information.st_mode & static_cast<mode_t>(S_IRWXG | S_IRWXO)) == 0;
#else
	#if defined(Q_OS_WIN)
			// Attributes alone cannot see a hard link: the POSIX rule above
			// requires exactly one name (st_nlink == 1), and NTFS answers the
			// same question through the open handle (BPR-0437).
			const auto handle = CreateFileW(
				aPath.c_str(),
				FILE_READ_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
				nullptr,
				OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
				nullptr);
			if (handle == INVALID_HANDLE_VALUE) {
				return false;
			}
			BY_HANDLE_FILE_INFORMATION information{ };
			const auto                 valid
				= GetFileInformationByHandle(handle, &information) != 0;
			static_cast<void>(CloseHandle(handle));
			return valid
				&& (information.dwFileAttributes
					& FILE_ATTRIBUTE_REPARSE_POINT)
				== 0U
				&& (information.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				== 0U
				&& information.nNumberOfLinks == 1U;
	#else
			return true;
	#endif
#endif
		}

		class private_input_file final
		{
		public:
			private_input_file()                                             = default;
			private_input_file(const private_input_file&)                    = delete;
			auto operator=(const private_input_file&) -> private_input_file& = delete;

			~private_input_file()
			{
#if defined(Q_OS_UNIX)
				if (Descriptor >= 0) {
					static_cast<void>(::close(Descriptor));
				}
#elif defined(Q_OS_WIN)
				if (Handle != INVALID_HANDLE_VALUE) {
					static_cast<void>(CloseHandle(Handle));
				}
#endif
			}

			[[nodiscard]] auto open(
				const std::filesystem::path& aPath,
				const std::uint64_t          aExpectedBytes) -> bool
			{
				if (
					aPath.empty() || !aPath.is_absolute()
					|| !private_directory(aPath.parent_path())) {
					return false;
				}
#if defined(Q_OS_UNIX)
				Descriptor = ::open(aPath.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
				if (Descriptor < 0) {
					return false;
				}
				struct stat information{ };
				return ::fstat(Descriptor, &information) == 0
					&& S_ISREG(information.st_mode)
					&& information.st_uid == ::geteuid()
					&& information.st_nlink == 1
					&& (information.st_mode & static_cast<mode_t>(S_IRWXG | S_IRWXO)) == 0
					&& information.st_size >= 0
					&& static_cast<std::uint64_t>(information.st_size)
					== aExpectedBytes;
#elif defined(Q_OS_WIN)
				// [[BPR-1040]]. Opened with no sharing, so a scanner still reading
				// the spool this adapter just wrote refuses it for a moment.
				const auto opened = platform::retry_while_held(platform::held_errors::sharing_lock_and_access_denied, [&]() -> DWORD {
					Handle = CreateFileW(
						aPath.c_str(),
						GENERIC_READ,
						0U,
						nullptr,
						OPEN_EXISTING,
						FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT
							| FILE_FLAG_SEQUENTIAL_SCAN,
						nullptr);
					return Handle != INVALID_HANDLE_VALUE ? ERROR_SUCCESS : GetLastError();
				});
				if (opened != ERROR_SUCCESS) {
					return false;
				}
				FILE_ATTRIBUTE_TAG_INFO    tag{ };
				BY_HANDLE_FILE_INFORMATION information{ };
				LARGE_INTEGER              size{ };
				return GetFileInformationByHandleEx(
						   Handle,
						   FileAttributeTagInfo,
						   &tag,
						   sizeof(tag))
					!= 0
					&& (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0U
					&& (tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0U
					&& GetFileInformationByHandle(Handle, &information) != 0
					&& information.nNumberOfLinks == 1U
					&& GetFileSizeEx(Handle, &size) != 0 && size.QuadPart >= 0
					&& static_cast<std::uint64_t>(size.QuadPart)
					== aExpectedBytes;
#else
				static_cast<void>(aExpectedBytes);
				return false;
#endif
			}

			[[nodiscard]] auto read(const std::span<char> aDestination)
				-> std::optional<std::size_t>
			{
#if defined(Q_OS_UNIX)
				for (;;) {
					const auto received = ::read(
						Descriptor,
						aDestination.data(),
						aDestination.size());
					if (received < 0 && errno == EINTR) {
						continue;
					}
					if (received < 0) {
						return std::nullopt;
					}
					return static_cast<std::size_t>(received);
				}
#elif defined(Q_OS_WIN)
				const auto requested = static_cast<DWORD>(
					std::min<std::size_t>(
						aDestination.size(),
						std::numeric_limits<DWORD>::max()));
				DWORD received = 0U;
				if (
					ReadFile(
						Handle,
						aDestination.data(),
						requested,
						&received,
						nullptr)
					== 0) {
					return std::nullopt;
				}
				return static_cast<std::size_t>(received);
#else
				static_cast<void>(aDestination);
				return std::nullopt;
#endif
			}

		private:
#if defined(Q_OS_UNIX)
			int Descriptor = -1;
#elif defined(Q_OS_WIN)
			HANDLE Handle = INVALID_HANDLE_VALUE;
#endif
		};

		[[nodiscard]] auto regular_executable(
			const std::filesystem::path& aPath) -> bool
		{
			std::error_code error;
			const auto      status = std::filesystem::status(aPath, error);
			if (error || !std::filesystem::is_regular_file(status)) {
				return false;
			}
#if defined(Q_OS_WIN)
			return true;
#else
			const auto permissions = status.permissions();
			return (permissions
					& (std::filesystem::perms::owner_exec
					   | std::filesystem::perms::group_exec
					   | std::filesystem::perms::others_exec))
				!= std::filesystem::perms::none;
#endif
		}

		enum class exact_artifact_kind : std::uint8_t {
			regular_file,
			directory,
		};

		struct exact_artifact_identity
		{
			exact_artifact_kind Kind       = exact_artifact_kind::regular_file;
			std::uint64_t       Volume     = 0U;
			std::uint64_t       ObjectHigh = 0U;
			std::uint64_t       ObjectLow  = 0U;

			auto operator<=>(const exact_artifact_identity&) const = default;
		};

		[[nodiscard]] constexpr auto workspace_directory_identity(
			const exact_artifact_identity& aIdentity) noexcept
			-> application::agent_workspace_directory_identity
		{
			return {
				.Opaque = {
					static_cast<std::uint64_t>(aIdentity.Kind) + 1U,
					aIdentity.Volume,
					aIdentity.ObjectHigh,
					aIdentity.ObjectLow,
				},
			};
		}

		[[nodiscard]] constexpr auto exact_directory_identity(
			const application::agent_workspace_directory_identity& aIdentity) noexcept
			-> std::optional<exact_artifact_identity>
		{
			if (
				!application::valid(aIdentity)
				|| aIdentity.Opaque[0]
					!= static_cast<std::uint64_t>(exact_artifact_kind::directory) + 1U) {
				return std::nullopt;
			}
			return exact_artifact_identity{
				.Kind       = exact_artifact_kind::directory,
				.Volume     = aIdentity.Opaque[1],
				.ObjectHigh = aIdentity.Opaque[2],
				.ObjectLow  = aIdentity.Opaque[3],
			};
		}

#if defined(Q_OS_UNIX)
		[[nodiscard]] auto exact_identity(
			const struct stat&        aInformation,
			const exact_artifact_kind aKind)
			-> std::optional<exact_artifact_identity>
		{
			const auto expectedType = aKind == exact_artifact_kind::regular_file
				? S_ISREG(aInformation.st_mode)
				: S_ISDIR(aInformation.st_mode);
			if (
				!expectedType || aInformation.st_uid != ::geteuid()
				|| aInformation.st_nlink == 0
				|| (aKind == exact_artifact_kind::regular_file
					&& aInformation.st_nlink != 1)) {
				return std::nullopt;
			}
			return exact_artifact_identity{
				.Kind       = aKind,
				.Volume     = static_cast<std::uint64_t>(aInformation.st_dev),
				.ObjectHigh = 0U,
				.ObjectLow  = static_cast<std::uint64_t>(aInformation.st_ino),
			};
		}

		[[nodiscard]] auto exact_identity(
			const int                 aDescriptor,
			const exact_artifact_kind aKind)
			-> std::optional<exact_artifact_identity>
		{
			struct stat information{ };
			return ::fstat(aDescriptor, &information) == 0
				? exact_identity(information, aKind)
				: std::nullopt;
		}
#elif defined(Q_OS_WIN)
		[[nodiscard]] auto exact_identity(
			const HANDLE              handle,
			const exact_artifact_kind kind)
			-> std::optional<exact_artifact_identity>
		{
			FILE_ATTRIBUTE_TAG_INFO    tag{ };
			BY_HANDLE_FILE_INFORMATION information{ };
			if (
				GetFileInformationByHandleEx(
					handle,
					FileAttributeTagInfo,
					&tag,
					sizeof(tag))
					== 0
				|| (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U
				|| GetFileInformationByHandle(handle, &information) == 0
				|| information.nNumberOfLinks == 0U
				|| (kind == exact_artifact_kind::regular_file
					&& information.nNumberOfLinks != 1U)) {
				return std::nullopt;
			}
			const auto directory = (tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U;
			if (
				directory
				!= (kind == exact_artifact_kind::directory)) {
				return std::nullopt;
			}
			return exact_artifact_identity{
				.Kind   = kind,
				.Volume = static_cast<std::uint64_t>(
					information.dwVolumeSerialNumber),
				.ObjectHigh = static_cast<std::uint64_t>(
					information.nFileIndexHigh),
				.ObjectLow = static_cast<std::uint64_t>(
					information.nFileIndexLow),
			};
		}
#endif

		[[nodiscard]] auto exact_identity(
			const std::filesystem::path& aPath,
			const exact_artifact_kind    aKind)
			-> std::optional<exact_artifact_identity>
		{
#if defined(Q_OS_UNIX)
			struct stat information{ };
			return ::lstat(aPath.c_str(), &information) == 0
				? exact_identity(information, aKind)
				: std::nullopt;
#elif defined(Q_OS_WIN)
			const auto handle = CreateFileW(
				aPath.c_str(),
				FILE_READ_ATTRIBUTES,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
				nullptr,
				OPEN_EXISTING,
				FILE_FLAG_OPEN_REPARSE_POINT
					| FILE_FLAG_BACKUP_SEMANTICS,
				nullptr);
			if (handle == INVALID_HANDLE_VALUE) {
				return std::nullopt;
			}
			const auto result = exact_identity(handle, aKind);
			static_cast<void>(CloseHandle(handle));
			return result;
#else
			static_cast<void>(aPath);
			static_cast<void>(aKind);
			return std::nullopt;
#endif
		}

		class process_boundary_lock final
		{
		public:
			explicit process_boundary_lock(
				const std::filesystem::path& aIsolation,
				const std::stop_token        aStop = { })
			{
				if (aStop.stop_requested()) {
					return;
				}
				const auto path     = aIsolation / ".git-process-boundary.lock";
				const auto deadline = clock::now() + start_timeout;
#if defined(Q_OS_UNIX)
				Descriptor = ::open(
					path.c_str(),
					O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_CREAT,
					S_IRUSR | S_IWUSR);
				if (Descriptor < 0) {
					return;
				}
				const auto identity = exact_identity(
					Descriptor,
					exact_artifact_kind::regular_file);
				if (
					!identity.has_value()
					|| ::fchmod(Descriptor, S_IRUSR | S_IWUSR) != 0) {
					return;
				}
				for (;;) {
					if (::flock(Descriptor, LOCK_EX | LOCK_NB) == 0) {
						Locked = true;
						return;
					}
					if (errno != EWOULDBLOCK && errno != EAGAIN && errno != EINTR) {
						return;
					}
					if (clock::now() >= deadline) {
						return;
					}
					if (aStop.stop_requested()) {
						return;
					}
					std::this_thread::sleep_for(wait_slice);
				}
#elif defined(Q_OS_WIN)
				while (
					clock::now() < deadline
					&& !aStop.stop_requested()) {
					Handle = CreateFileW(
						path.c_str(),
						GENERIC_READ | GENERIC_WRITE,
						0U,
						nullptr,
						OPEN_ALWAYS,
						FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
						nullptr);
					if (Handle != INVALID_HANDLE_VALUE) {
						const auto identity = exact_identity(
							Handle,
							exact_artifact_kind::regular_file);
						if (identity.has_value()) {
							Locked = true;
							return;
						}
						static_cast<void>(CloseHandle(Handle));
						Handle = INVALID_HANDLE_VALUE;
						return;
					}
					std::this_thread::sleep_for(wait_slice);
				}
#else
				static_cast<void>(path);
				static_cast<void>(deadline);
#endif
			}

			process_boundary_lock(const process_boundary_lock&) = delete;
			auto operator=(const process_boundary_lock&)
				-> process_boundary_lock& = delete;

			~process_boundary_lock()
			{
#if defined(Q_OS_UNIX)
				if (Descriptor >= 0) {
					if (Locked) {
						static_cast<void>(::flock(Descriptor, LOCK_UN));
					}
					static_cast<void>(::close(Descriptor));
				}
#elif defined(Q_OS_WIN)
				if (Handle != INVALID_HANDLE_VALUE) {
					static_cast<void>(CloseHandle(Handle));
				}
#endif
			}

			[[nodiscard]] auto valid() const noexcept -> bool
			{
				return Locked;
			}

		private:
			bool Locked = false;
#if defined(Q_OS_UNIX)
			int Descriptor = -1;
#elif defined(Q_OS_WIN)
			HANDLE Handle = INVALID_HANDLE_VALUE;
#endif
		};

		auto make_private_directory(
			const std::filesystem::path& aPath) -> bool
		{
			if (aPath.empty() || !aPath.is_absolute()) {
				return false;
			}
			std::error_code error;
			const auto      status = std::filesystem::symlink_status(aPath, error);
			if (
				error
				&& error
					!= std::errc::no_such_file_or_directory) {
				return false;
			}
			if (
				!error
				&& status.type() != std::filesystem::file_type::not_found) {
				return private_directory(aPath);
			}
			error.clear();
			if (
				!private_directory(aPath.parent_path())
				|| !std::filesystem::create_directory(aPath, error)
				|| error) {
				return false;
			}
			std::filesystem::permissions(
				aPath,
				std::filesystem::perms::owner_all,
				std::filesystem::perm_options::replace,
				error);
			return !error && private_directory(aPath);
		}

		auto write_private_file(
			const std::filesystem::path&     aPath,
			const std::span<const std::byte> aBytes) -> bool
		{
			if (
				aPath.empty() || !aPath.is_absolute()
				|| !private_directory(aPath.parent_path())) {
				return false;
			}
#if defined(Q_OS_UNIX)
			struct stat before{ };
			const auto  existed = ::lstat(aPath.c_str(), &before) == 0;
			if (
				existed
				&& (!S_ISREG(before.st_mode)
					|| before.st_uid != ::geteuid()
					|| before.st_nlink != 1
					|| (before.st_mode & static_cast<mode_t>(S_IRWXG | S_IRWXO)) != 0)) {
				return false;
			}
			if (!existed && errno != ENOENT) {
				return false;
			}

			const auto flags = O_WRONLY | O_CLOEXEC | O_NOFOLLOW
				| (existed ? 0 : O_CREAT | O_EXCL);
			const auto descriptor = ::open(aPath.c_str(), flags, S_IRUSR | S_IWUSR);
			if (descriptor < 0) {
				return false;
			}
			const auto closeDescriptor =
				[descriptor]() noexcept {
					return ::close(descriptor) == 0;
				};

			struct stat opened{ };
			auto        valid = ::fstat(descriptor, &opened) == 0
				&& S_ISREG(opened.st_mode)
				&& opened.st_uid == ::geteuid()
				&& opened.st_nlink == 1
				&& (!existed
					|| (opened.st_dev == before.st_dev
						&& opened.st_ino == before.st_ino))
				&& ::fchmod(descriptor, S_IRUSR | S_IWUSR) == 0
				&& ::ftruncate(descriptor, 0) == 0;
			std::size_t offset = 0U;
			while (valid && offset < aBytes.size()) {
				const auto written = ::write(
					descriptor,
					aBytes.data() + offset,
					aBytes.size() - offset);
				if (written < 0 && errno == EINTR) {
					continue;
				}
				if (written <= 0) {
					valid = false;
					break;
				}
				offset += static_cast<std::size_t>(written);
			}
			valid             = valid && ::fsync(descriptor) == 0;
			const auto closed = closeDescriptor();
			return valid && closed && private_regular_file(aPath);
#elif defined(Q_OS_WIN)
			const auto attributes = GetFileAttributesW(aPath.c_str());
			const auto existed    = attributes != INVALID_FILE_ATTRIBUTES;
			if (
				existed
				&& ((attributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U
					|| (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0U)) {
				return false;
			}
			const auto handle = CreateFileW(
				aPath.c_str(),
				GENERIC_WRITE,
				0U,
				nullptr,
				existed ? OPEN_EXISTING : CREATE_NEW,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
				nullptr);
			if (handle == INVALID_HANDLE_VALUE) {
				return false;
			}
			FILE_ATTRIBUTE_TAG_INFO    tag{ };
			BY_HANDLE_FILE_INFORMATION information{ };
			LARGE_INTEGER              beginning{ };
			auto                       valid = GetFileInformationByHandleEx(
												   handle,
												   FileAttributeTagInfo,
												   &tag,
												   sizeof(tag))
					!= 0
				&& (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0U
				&& GetFileInformationByHandle(handle, &information) != 0
				&& information.nNumberOfLinks == 1U
				&& SetFilePointerEx(handle, beginning, nullptr, FILE_BEGIN) != 0
				&& SetEndOfFile(handle) != 0;
			std::size_t offset = 0U;
			while (valid && offset < aBytes.size()) {
				const auto remaining = std::min<std::size_t>(
					aBytes.size() - offset,
					std::numeric_limits<DWORD>::max());
				DWORD written = 0U;
				valid         = WriteFile(
									handle,
									aBytes.data() + offset,
									static_cast<DWORD>(remaining),
									&written,
									nullptr)
						!= 0
					&& written != 0U;
				offset += written;
			}
			valid             = valid && FlushFileBuffers(handle) != 0;
			const auto closed = CloseHandle(handle) != 0;
			return valid && closed && private_regular_file(aPath);
#else
			std::error_code error;
			const auto      status = std::filesystem::symlink_status(aPath, error);
			if (
				error
				|| (status.type() != std::filesystem::file_type::not_found
					&& (status.type()
							!= std::filesystem::file_type::regular
						|| std::filesystem::is_symlink(status)))) {
				return false;
			}
			try {
				std::ofstream output{
					aPath,
					std::ios::binary | std::ios::trunc
				};
				output.write(
					reinterpret_cast<const char*>(aBytes.data()),
					static_cast<std::streamsize>(aBytes.size()));
				output.flush();
				output.close();
				if (!output) {
					return false;
				}
			} catch (...) {
				return false;
			}
			std::filesystem::permissions(
				aPath,
				std::filesystem::perms::owner_read
					| std::filesystem::perms::owner_write,
				std::filesystem::perm_options::replace,
				error);
			return !error && private_regular_file(aPath);
#endif
		}

		auto write_private_file(
			const std::filesystem::path& aPath,
			const std::string_view       aBytes) -> bool
		{
			return write_private_file(
				aPath,
				std::as_bytes(std::span{ aBytes }));
		}

		struct new_private_file_result
		{
			bool                                   Created  = false;
			bool                                   Complete = false;
			std::optional<exact_artifact_identity> Identity;
		};

		[[nodiscard]] auto write_new_private_file(
			const std::filesystem::path&     aPath,
			const std::span<const std::byte> aBytes)
			-> new_private_file_result
		{
			if (
				aPath.empty() || !aPath.is_absolute()
				|| !private_directory(aPath.parent_path())) {
				return { };
			}
#if defined(Q_OS_UNIX)
			const auto descriptor = ::open(
				aPath.c_str(),
				O_WRONLY | O_CLOEXEC | O_NOFOLLOW | O_CREAT | O_EXCL,
				S_IRUSR | S_IWUSR);
			if (descriptor < 0) {
				return { };
			}
			auto        complete = true;
			struct stat opened{ };
			complete = ::fstat(descriptor, &opened) == 0
				&& S_ISREG(opened.st_mode)
				&& opened.st_uid == ::geteuid()
				&& opened.st_nlink == 1
				&& (opened.st_mode & static_cast<mode_t>(S_IRWXG | S_IRWXO)) == 0;
			std::size_t offset = 0U;
			while (complete && offset < aBytes.size()) {
				const auto written = ::write(
					descriptor,
					aBytes.data() + offset,
					aBytes.size() - offset);
				if (written < 0 && errno == EINTR) {
					continue;
				}
				if (written <= 0) {
					complete = false;
					break;
				}
				offset += static_cast<std::size_t>(written);
			}
			complete          = complete && ::fsync(descriptor) == 0;
			const auto closed = ::close(descriptor) == 0;
			return {
				.Created  = true,
				.Complete = complete && closed && private_regular_file(aPath),
				.Identity = exact_identity(
					opened,
					exact_artifact_kind::regular_file),
			};
#elif defined(Q_OS_WIN)
			const auto handle = CreateFileW(
				aPath.c_str(),
				GENERIC_WRITE,
				0U,
				nullptr,
				CREATE_NEW,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT,
				nullptr);
			if (handle == INVALID_HANDLE_VALUE) {
				return { };
			}
			const auto identity = exact_identity(
				handle,
				exact_artifact_kind::regular_file);
			auto        complete = identity.has_value();
			std::size_t offset   = 0U;
			while (complete && offset < aBytes.size()) {
				const auto remaining = std::min<std::size_t>(
					aBytes.size() - offset,
					std::numeric_limits<DWORD>::max());
				DWORD written = 0U;
				complete      = WriteFile(
									handle,
									aBytes.data() + offset,
									static_cast<DWORD>(remaining),
									&written,
									nullptr)
						!= 0
					&& written != 0U;
				offset += written;
			}
			complete          = complete && FlushFileBuffers(handle) != 0;
			const auto closed = CloseHandle(handle) != 0;
			return {
				.Created  = true,
				.Complete = complete && closed && private_regular_file(aPath),
				.Identity = identity,
			};
#else
			std::ofstream output{
				aPath,
				std::ios::binary | std::ios::out | std::ios::noreplace
			};
			if (!output) {
				return { };
			}
			output.write(
				reinterpret_cast<const char*>(aBytes.data()),
				static_cast<std::streamsize>(aBytes.size()));
			output.flush();
			output.close();
			std::error_code error;
			std::filesystem::permissions(
				aPath,
				std::filesystem::perms::owner_read
					| std::filesystem::perms::owner_write,
				std::filesystem::perm_options::replace,
				error);
			return {
				.Created  = true,
				.Complete = !error && output && private_regular_file(aPath),
				.Identity = exact_identity(
					aPath,
					exact_artifact_kind::regular_file),
			};
#endif
		}

		[[nodiscard]] auto read_exact_file(
			const std::filesystem::path& aPath,
			const std::string_view       aExpected) -> bool
		{
			try {
				if (!private_regular_file(aPath)) {
					return false;
				}
				std::ifstream input{ aPath, std::ios::binary };
				if (!input) {
					return false;
				}
				std::string value{
					std::istreambuf_iterator<char>{ input },
					std::istreambuf_iterator<char>{ }
				};
				return !input.bad() && value == aExpected;
			} catch (...) {
				return false;
			}
		}

		[[nodiscard]] auto equal_private_files(
			const std::filesystem::path& aLeft,
			const std::filesystem::path& aRight,
			const std::uint64_t          aExpectedBytes) -> bool
		{
			try {
				if (
					!private_regular_file(aLeft)
					|| !private_regular_file(aRight)) {
					return false;
				}
				std::error_code error;
				const auto      leftSize = std::filesystem::file_size(aLeft, error);
				if (error || leftSize != aExpectedBytes) {
					return false;
				}
				const auto rightSize = std::filesystem::file_size(aRight, error);
				if (error || rightSize != aExpectedBytes) {
					return false;
				}

				std::ifstream leftInput{ aLeft, std::ios::binary };
				std::ifstream rightInput{ aRight, std::ios::binary };
				if (!leftInput || !rightInput) {
					return false;
				}
				std::array<char, 64U * 1024U> leftBuffer{ };
				std::array<char, 64U * 1024U> rightBuffer{ };
				auto                          remaining = aExpectedBytes;
				while (remaining != 0U) {
					const auto requested = static_cast<std::streamsize>(
						std::min<std::uint64_t>(
							leftBuffer.size(),
							remaining));
					leftInput.read(leftBuffer.data(), requested);
					rightInput.read(rightBuffer.data(), requested);
					if (
						leftInput.gcount() != requested
						|| rightInput.gcount() != requested
						|| !std::equal(
							leftBuffer.begin(),
							leftBuffer.begin() + requested,
							rightBuffer.begin())) {
						return false;
					}
					remaining -= static_cast<std::uint64_t>(requested);
				}
				return !leftInput.bad() && !rightInput.bad();
			} catch (...) {
				return false;
			}
		}

		[[nodiscard]] constexpr auto lower_hex_digit(
			const std::uint8_t aNibble) noexcept -> char
		{
			return aNibble < 10U
				? static_cast<char>('0' + aNibble)
				: static_cast<char>('a' + (aNibble - 10U));
		}

		template <typename Bytes>
		[[nodiscard]] auto lower_hex(const Bytes& aBytes) -> std::string
		{
			std::string result;
			result.reserve(aBytes.size() * 2U);
			for (const auto byte : aBytes) {
				result.push_back(lower_hex_digit(
					static_cast<std::uint8_t>(byte >> 4U)));
				result.push_back(lower_hex_digit(
					static_cast<std::uint8_t>(byte & 0x0fU)));
			}
			return result;
		}

		// [[BPR-0970]]. The output readers live in git_process_output.hpp, where
		// the parser fuzz target reaches them.
		using detail::hex_value;
		using detail::parse_object;
		using detail::tree_entry_path;
		using detail::tree_entry_path_text;
		using detail::valid_tree_entry_path;

		template <typename Object>
		[[nodiscard]] auto object_text(const Object& aObject) -> std::string
		{
			const auto byteCount = aObject.Algorithm == git_hash_algorithm::sha1 ? 20U : 32U;
			return lower_hex(
				std::span{ aObject.Digest }.first(byteCount));
		}

		[[nodiscard]] auto validate_installed_pack(
			const std::filesystem::path& aRepository,
			const git_pack_id&           aPack,
			const std::filesystem::path& aSpool,
			const std::uint64_t          aExpectedBytes) -> bool
		{
			const auto packDirectory = aRepository / "objects" / "pack";
			if (!private_directory(packDirectory)) {
				return false;
			}
			const auto stem           = "pack-" + object_text(aPack);
			const auto installedPack  = packDirectory / (stem + ".pack");
			const auto installedIndex = packDirectory / (stem + ".idx");
			const auto reverseIndex   = packDirectory / (stem + ".rev");
			if (
				!equal_private_files(
					aSpool,
					installedPack,
					aExpectedBytes)
				|| !private_regular_file(installedIndex)) {
				return false;
			}
			std::error_code error;
			const auto      indexBytes = std::filesystem::file_size(installedIndex, error);
			if (
				error || indexBytes == 0U
				|| indexBytes > maximum_pack_index_bytes) {
				return false;
			}
			return !std::filesystem::exists(reverseIndex, error) && !error;
		}

		[[nodiscard]] auto valid_hash_algorithm(
			const git_hash_algorithm aAlgorithm) noexcept -> bool
		{
			return aAlgorithm == git_hash_algorithm::sha1
				|| aAlgorithm == git_hash_algorithm::sha256;
		}

		[[nodiscard]] auto valid_fixed_hex(
			const std::string_view aValue,
			const std::size_t      aSize) noexcept -> bool
		{
			return aValue.size() == aSize
				&& std::all_of(
					   aValue.begin(),
					   aValue.end(),
					   [](const char aCharacter) {
						   return hex_value(aCharacter).has_value();
					   });
		}

		/// \brief [[BPR-2246]]. A linked clone's shallow list (its `shallow`
		/// file: one boundary commit per line), checked line by line; empty when
		/// the clone is not shallow, nothing when the list cannot be read or is
		/// not one.
		[[nodiscard]] auto shallow_boundary(const std::filesystem::path& aList, const std::size_t aHashBytes) -> std::optional<std::string>
		{
			constexpr auto maximumShallowListBytes = std::uintmax_t{ 4U } * 1024U * 1024U;
			try {
				std::error_code error;
				const auto      status = std::filesystem::status(aList, error);
				if (error == std::errc::no_such_file_or_directory || (!error && status.type() == std::filesystem::file_type::not_found)) {
					return std::string{ };
				}
				if (error || status.type() != std::filesystem::file_type::regular || std::filesystem::file_size(aList, error) > maximumShallowListBytes || error) {
					return std::nullopt;
				}
				std::ifstream input{ aList, std::ios::binary };
				if (!input.is_open()) {
					return std::nullopt;
				}
				auto text = std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
				if (input.bad() || text.size() > maximumShallowListBytes) {
					return std::nullopt;
				}
				for (auto rest = std::string_view{ text }; !rest.empty();) {
					const auto end = rest.find('\n');
					if (end == std::string_view::npos || !valid_fixed_hex(rest.substr(0U, end), aHashBytes)) {
						return std::nullopt;
					}
					rest.remove_prefix(end + 1U);
				}
				return text;
			} catch (...) {
				return std::nullopt;
			}
		}

		// Git supplies only object IDs here (--no-object-names), never path text.
		[[nodiscard]] auto workspace_missing_objects(std::string_view aOutput, std::size_t aHashBytes) -> std::optional<std::set<std::string>>
		{
			auto missing = std::set<std::string>{ };
			auto count   = std::size_t{ 0U };
			while (!aOutput.empty()) {
				const auto newline = aOutput.find('\n');
				if (newline == std::string_view::npos || ++count > 262144U) {
					return std::nullopt;
				}
				auto       line         = aOutput.substr(0U, newline);
				const bool absentObject = line.starts_with('?');
				if (absentObject) {
					line.remove_prefix(1U);
				}
				if (!valid_fixed_hex(line, aHashBytes)) {
					return std::nullopt;
				}
				if (absentObject) {
					missing.emplace(line);
				}
				aOutput.remove_prefix(newline + 1U);
			}
			return missing;
		}

		[[nodiscard]] auto ordinal_text(
			const std::uint64_t aOrdinal) -> std::string
		{
			std::array<std::uint8_t, 8U> bytes{ };
			for (std::size_t index = 0; index < bytes.size(); ++index) {
				const auto shift = static_cast<unsigned int>((bytes.size() - index - 1U) * 8U);
				bytes[index]     = static_cast<std::uint8_t>(aOrdinal >> shift);
			}
			return lower_hex(bytes);
		}

		[[nodiscard]] auto ref_text(
			const application::git_private_ref& aRef)
			-> std::optional<std::string>
		{
			return std::visit(
				[](const auto& aValue) -> std::optional<std::string> {
					using value_type    = std::decay_t<decltype(aValue)>;
					const auto endpoint = aValue.Endpoint
							== application::git_private_ref_endpoint::base
						? "base"
						: aValue.Endpoint
							== application::git_private_ref_endpoint::head
						? "head"
						: nullptr;
					if (endpoint == nullptr) {
						return std::nullopt;
					}
					if constexpr (
						std::is_same_v<
							value_type,
							application::git_staging_ref>) {
						if (!application::valid_identity(aValue.Operation)) {
							return std::nullopt;
						}
						return "refs/betterpullreview/v1/stage/"
							+ lower_hex(aValue.Operation.Bytes) + "/" + endpoint;
					} else {
						if (
							!application::valid_identity(aValue.Scope)
							|| aValue.Ordinal == 0U
							|| aValue.Ordinal
								> static_cast<std::uint64_t>(
									std::numeric_limits<std::int64_t>::max())) {
							return std::nullopt;
						}
						return "refs/betterpullreview/v1/scope/"
							+ lower_hex(aValue.Scope.Bytes) + "/epoch/"
							+ ordinal_text(aValue.Ordinal) + "/" + endpoint;
					}
				},
				aRef);
		}

#if defined(Q_OS_WIN)
		/// \brief [[BPR-1265]]. The kill-on-close job an unguarded Git is created
		/// in. [[BPR-2603]] moved it to the platform target, which the author's
		/// own Git runner shares; `job.holds` checks the child with
		/// `IsProcessInJob` there.
		using windows_job = bpr::platform::windows_kill_on_close_job;
#else
		/// \brief No job outside Windows: the process group is the tree.
		class windows_job final
		{
		public:
			[[nodiscard]] static auto holds(const qint64 /*aProcessId*/) noexcept -> bool { return true; }
			static auto               terminate() noexcept -> void { }
		};
#endif

		[[nodiscard]] auto drain_channel(
			QProcess&            aProcess,
			const process_stream aStream,
			const std::size_t    aLimit,
			std::size_t&         aConsumed,
			std::string*         aRetained)
			-> std::optional<git_process_failure>
		{
			const auto channel = aStream == process_stream::standard_output
				? QProcess::StandardOutput
				: QProcess::StandardError;
			const auto failure = aStream == process_stream::standard_output
				? git_process_failure::standard_output_limit
				: git_process_failure::standard_error_limit;
			aProcess.setReadChannel(channel);

			std::array<char, 16U * 1024U> buffer{ };
			while (aProcess.bytesAvailable() > 0) {
				const auto remaining = aLimit - aConsumed;
				const auto requested = std::min<std::size_t>(
					buffer.size(),
					remaining + 1U);
				const auto bytesRead = aProcess.read(
					buffer.data(),
					static_cast<qint64>(requested));
				if (bytesRead < 0) {
					return failure;
				}
				if (bytesRead == 0) {
					break;
				}
				const auto byteCount = static_cast<std::size_t>(bytesRead);
				if (byteCount > remaining) {
					return failure;
				}
				if (aRetained != nullptr) {
					aRetained->append(buffer.data(), byteCount);
				}
				aConsumed += byteCount;
			}
			return std::nullopt;
		}

		inline constexpr std::string_view diagnostic_whitespace    = " \t\n\v\f\r";
		inline constexpr std::string_view redacted_url_placeholder = "<redacted-url>";

		[[nodiscard]] auto remote_url_token(
			const std::string_view aToken) noexcept -> bool
		{
			if (aToken.find("://") != std::string_view::npos) {
				return true;
			}
			const auto separator          = aToken.find('@');
			const auto localPathSeparator = aToken.find_first_of("/\\");
			// SSH remotes have no path separator before `user@host:`. A separator
			// before the at-sign makes this a local path with a remote-shaped leaf.
			return separator != std::string_view::npos && separator != 0U
				&& separator + 1U < aToken.size()
				&& aToken[separator + 1U] != '{'
				&& (localPathSeparator == std::string_view::npos
					|| localPathSeparator > separator)
				&& aToken.find(':', separator + 1U) != std::string_view::npos;
		}

		/// \brief [[BPR-2295]]. The Git command an argument list runs, for
		/// the workspace's log line: the first argument that names one.
		[[nodiscard]] auto workspace_command_of(const std::vector<std::string>& aArguments) -> core::workspace_git_command
		{
			using command    = core::workspace_git_command;
			using named      = std::pair<std::string_view, command>;
			const auto known = std::array<named, 11U>{ named{ "init", command::init }, named{ "rev-parse", command::rev_parse }, named{ "ls-tree", command::ls_tree },
													   named{ "pack-objects", command::pack_objects }, named{ "rev-list", command::rev_list }, named{ "hash-object", command::hash_object },
													   named{ "index-pack", command::index_pack }, named{ "cat-file", command::cat_file }, named{ "read-tree", command::read_tree },
													   named{ "checkout-index", command::checkout_index }, named{ "config", command::config } };
			for (const auto& argument : aArguments) {
				if (const auto found = std::ranges::find(known, std::string_view{ argument }, &named::first); found != known.end()) {
					return found->second;
				}
			}
			return command::other;
		}

		/// \brief Removes remote tokens from retained subprocess diagnostic text.
		/// \details Replaces every whitespace-delimited URL or SSH-style remote
		/// token with a fixed placeholder, preserves all other text exactly, and
		/// bounds each append by the installed-Git standard-error limit, including
		/// replacements that expand the original token.
		[[nodiscard]] auto redacted_diagnostic(
			const std::string_view aText) -> std::string
		{
			std::string result;
			result.reserve(std::min(aText.size(), standard_error_limit));
			const auto append = [&result](const std::string_view aPart) {
				result.append(aPart.substr(0U, standard_error_limit - result.size()));
			};
			std::size_t index = 0U;
			while (index < aText.size() && result.size() < standard_error_limit) {
				const auto tokenStart = aText.find_first_not_of(
					diagnostic_whitespace,
					index);
				append(
					aText.substr(
						index,
						std::min(tokenStart, aText.size()) - index));
				if (tokenStart == std::string_view::npos) {
					break;
				}
				const auto tokenEnd = std::min(
					aText.find_first_of(diagnostic_whitespace, tokenStart),
					aText.size());
				const auto token = aText.substr(tokenStart, tokenEnd - tokenStart);
				append(
					remote_url_token(token)
						? redacted_url_placeholder
						: token);
				index = tokenEnd;
			}
			return result;
		}

		/// \brief Counts what `git fsck --connectivity-only` found, without repeating it.
		/// \details On a broken closure fsck writes `broken link` and `missing <type> <oid>`
		/// lines to standard output, exits non-zero and may leave standard error empty
		/// (BPR-0852). The summary keeps fixed words and counts only: never an object
		/// name, a path or an unrecognised line's text. Its input is the runner's
		/// retained output, which the standard-output limit already bounds.
		[[nodiscard]] auto summarize_connectivity_output(
			const std::string_view aOutput) -> std::string
		{
			static constexpr std::array<std::string_view, 4U> kinds{ "commit", "tree", "blob", "tag" };
			auto                                              missing = std::array<std::size_t, 4U>{ };
			std::size_t                                       broken  = 0U;
			std::size_t                                       other   = 0U;
			std::size_t                                       start   = 0U;
			while (start < aOutput.size()) {
				const auto end   = std::min(aOutput.find('\n', start), aOutput.size());
				const auto line  = aOutput.substr(start, end - start);
				start            = end + 1U;
				const auto first = line.find_first_not_of(' ');
				if (first == std::string_view::npos) {
					continue;
				}
				const auto text = line.substr(first);
				if (text.starts_with("broken link from ")) {
					++broken;
					continue;
				}
				// The second line of a `broken link` report is indented.
				if (first != 0U && text.starts_with("to ")) {
					continue;
				}
				if (first == 0U && text.starts_with("missing ")) {
					const auto rest  = text.substr(8U);
					const auto type  = rest.substr(0U, rest.find(' '));
					const auto found = std::ranges::find(kinds, type);
					if (found != kinds.end() && type.size() != rest.size()) {
						++missing[static_cast<std::size_t>(found - kinds.begin())];
						continue;
					}
				}
				++other;
			}
			std::string summary;
			const auto  append = [&](const std::size_t aCount, const std::string_view aNoun) {
				if (aCount == 0U) {
					return;
				}
				summary += summary.empty() ? "fsck reported " : ", ";
				summary += std::to_string(aCount);
				summary += ' ';
				summary += aNoun;
				if (aCount != 1U) {
					summary += 's';
				}
			};
			for (std::size_t index = 0U; index < kinds.size(); ++index) {
				append(missing[index], "missing " + std::string{ kinds[index] });
			}
			append(broken, "broken link");
			append(other, "other line");
			return summary;
		}

		/// \brief Appends a fixed output summary to a redacted diagnostic within the stderr limit.
		[[nodiscard]] auto with_output_summary(
			std::string            aDiagnostic,
			const std::string_view aSummary) -> std::string
		{
			if (aSummary.empty() || aSummary.size() >= standard_error_limit) {
				return aDiagnostic;
			}
			if (aDiagnostic.size() > standard_error_limit - aSummary.size() - 1U) {
				aDiagnostic.resize(standard_error_limit - aSummary.size() - 1U);
			}
			if (!aDiagnostic.empty() && aDiagnostic.back() != '\n') {
				aDiagnostic.push_back('\n');
			}
			aDiagnostic.append(aSummary);
			return aDiagnostic;
		}

		/// \brief Git's own default severity for one fsck message identifier.
		enum class fsck_severity : std::uint8_t {
			fatal,
			error,
			warn,
			info,
			ignored,
		};

		/// \brief One entry of Git's fsck message table, as this adapter reads it.
		///
		/// \details `Since*` is the oldest Git measured to recognise the
		/// identifier, never this machine's version. Git answers an identifier
		/// it does not know with `fatal: Unhandled message id` and exits 128, so
		/// shipping one an installation has never heard of would fail every
		/// import on it. An identifier is therefore only ever offered to an
		/// installation at or above its recorded version, and a version recorded
		/// too high only leaves that Git as strict as it is today. BPR-0880
		/// measured every row against Git 2.34.1, Git 2.39.5 — the oldest
		/// admitted Git that could be obtained — and Git 2.53.0. A row recorded
		/// at 2.39.0 is one the 2.34.1 probe already knew, and Git does not
		/// retire message identifiers, so the admitted floor knows it too.
		struct fsck_message final
		{
			std::string_view Id;
			fsck_severity    Severity;
			std::uint32_t    SinceMajor;
			std::uint32_t    SinceMinor;
			std::uint32_t    SincePatch;
		};

		/// \brief Whether the installation is new enough to know an identifier.
		[[nodiscard]] auto knows_fsck_message(
			const application::git_installation& aInstallation,
			const fsck_message&                  aMessage) -> bool
		{
			if (aInstallation.VersionMajor != aMessage.SinceMajor) {
				return aInstallation.VersionMajor > aMessage.SinceMajor;
			}
			if (aInstallation.VersionMinor != aMessage.SinceMinor) {
				return aInstallation.VersionMinor > aMessage.SinceMinor;
			}
			return aInstallation.VersionPatch >= aMessage.SincePatch;
		}

		/// \brief Git's object-level fsck messages with their default severities.
		///
		/// \details Read from Git 2.53.0's own `git fsck` message table and
		/// confirmed by running `index-pack` against objects that trigger them
		/// (BPR-0880). Ref-storage identifiers (`badRefContent`, `symlinkRef`,
		/// the `packed-refs` and reftable families) are absent on purpose:
		/// `index-pack` inspects objects and can never report them, so naming
		/// them would only add identifiers an older Git might not know.
		///
		/// The `warn` and `info` rows the installation is old enough to know are
		/// the closed list this adapter passes to Git. `git clone` accepts every
		/// one of them, Git's own transfer path leaves `fetch.fsckObjects` false,
		/// and this cache verifies pack closure separately with
		/// `verify_connectivity`, so refusing a repository Git itself accepts
		/// costs the reviewer the whole pull request for integrity the product
		/// does not rely on. `=ignore` rather than `=warn` because `=warn` still
		/// writes the finding to standard error and an accepted exit that wrote
		/// to standard error is malformed output here, which would leave the
		/// repository just as unopenable while quietly weakening BPR-0846's
		/// exact-output rule. `info` is in the list for that second reason
		/// alone: it never made `index-pack` exit nonzero, but the `warning:`
		/// line it wrote reached the same dead end.
		///
		/// `error` rows stay fatal, and the two `fatal` rows cannot be demoted
		/// at all — Git answers `fatal: Cannot demote ... to ignore`. Both kinds
		/// are listed anyway so that a refusal can be named rather than reported
		/// as a bare process failure.
		// BPR_0880_FSCK_MESSAGE_TABLE_BEGIN
		inline constexpr std::array<fsck_message, 60U> fsck_messages{ {
			{ "badDate", fsck_severity::error, 2U, 39U, 0U },
			{ "badDateOverflow", fsck_severity::error, 2U, 39U, 0U },
			{ "badEmail", fsck_severity::error, 2U, 39U, 0U },
			{ "badFilemode", fsck_severity::info, 2U, 39U, 0U },
			{ "badGpgsig", fsck_severity::error, 2U, 53U, 0U },
			{ "badHeaderContinuation", fsck_severity::error, 2U, 53U, 0U },
			{ "badName", fsck_severity::error, 2U, 39U, 0U },
			{ "badObjectSha1", fsck_severity::error, 2U, 39U, 0U },
			{ "badParentSha1", fsck_severity::error, 2U, 39U, 0U },
			{ "badTagName", fsck_severity::info, 2U, 39U, 0U },
			{ "badTimezone", fsck_severity::error, 2U, 39U, 0U },
			{ "badTree", fsck_severity::error, 2U, 39U, 0U },
			{ "badTreeSha1", fsck_severity::error, 2U, 39U, 0U },
			{ "badType", fsck_severity::error, 2U, 39U, 0U },
			{ "duplicateEntries", fsck_severity::error, 2U, 39U, 0U },
			{ "emptyName", fsck_severity::warn, 2U, 39U, 0U },
			{ "extraHeaderEntry", fsck_severity::ignored, 2U, 39U, 0U },
			{ "fullPathname", fsck_severity::warn, 2U, 39U, 0U },
			{ "gitattributesBlob", fsck_severity::error, 2U, 39U, 5U },
			{ "gitattributesLarge", fsck_severity::error, 2U, 39U, 5U },
			{ "gitattributesLineLength", fsck_severity::error, 2U, 39U, 5U },
			{ "gitattributesMissing", fsck_severity::error, 2U, 39U, 5U },
			{ "gitattributesSymlink", fsck_severity::info, 2U, 39U, 0U },
			{ "gitignoreSymlink", fsck_severity::info, 2U, 39U, 0U },
			{ "gitmodulesBlob", fsck_severity::error, 2U, 39U, 0U },
			{ "gitmodulesLarge", fsck_severity::error, 2U, 39U, 0U },
			{ "gitmodulesMissing", fsck_severity::error, 2U, 39U, 0U },
			{ "gitmodulesName", fsck_severity::error, 2U, 39U, 0U },
			{ "gitmodulesParse", fsck_severity::info, 2U, 39U, 0U },
			{ "gitmodulesPath", fsck_severity::error, 2U, 39U, 0U },
			{ "gitmodulesSymlink", fsck_severity::error, 2U, 39U, 0U },
			{ "gitmodulesUpdate", fsck_severity::error, 2U, 39U, 0U },
			{ "gitmodulesUrl", fsck_severity::error, 2U, 39U, 0U },
			{ "hasDot", fsck_severity::warn, 2U, 39U, 0U },
			{ "hasDotdot", fsck_severity::warn, 2U, 39U, 0U },
			{ "hasDotgit", fsck_severity::warn, 2U, 39U, 0U },
			{ "largePathname", fsck_severity::warn, 2U, 53U, 0U },
			{ "mailmapSymlink", fsck_severity::info, 2U, 39U, 0U },
			{ "missingAuthor", fsck_severity::error, 2U, 39U, 0U },
			{ "missingCommitter", fsck_severity::error, 2U, 39U, 0U },
			{ "missingEmail", fsck_severity::error, 2U, 39U, 0U },
			{ "missingNameBeforeEmail", fsck_severity::error, 2U, 39U, 0U },
			{ "missingObject", fsck_severity::error, 2U, 39U, 0U },
			{ "missingSpaceBeforeDate", fsck_severity::error, 2U, 39U, 0U },
			{ "missingSpaceBeforeEmail", fsck_severity::error, 2U, 39U, 0U },
			{ "missingTag", fsck_severity::error, 2U, 39U, 0U },
			{ "missingTagEntry", fsck_severity::error, 2U, 39U, 0U },
			{ "missingTaggerEntry", fsck_severity::info, 2U, 39U, 0U },
			{ "missingTree", fsck_severity::error, 2U, 39U, 0U },
			{ "missingType", fsck_severity::error, 2U, 39U, 0U },
			{ "missingTypeEntry", fsck_severity::error, 2U, 39U, 0U },
			{ "multipleAuthors", fsck_severity::error, 2U, 39U, 0U },
			{ "nulInCommit", fsck_severity::warn, 2U, 39U, 0U },
			{ "nulInHeader", fsck_severity::fatal, 2U, 39U, 0U },
			{ "nullSha1", fsck_severity::warn, 2U, 39U, 0U },
			{ "treeNotSorted", fsck_severity::error, 2U, 39U, 0U },
			{ "unknownType", fsck_severity::error, 2U, 39U, 0U },
			{ "unterminatedHeader", fsck_severity::fatal, 2U, 39U, 0U },
			{ "zeroPaddedDate", fsck_severity::error, 2U, 39U, 0U },
			{ "zeroPaddedFilemode", fsck_severity::warn, 2U, 39U, 0U },
		} };
		// BPR_0880_FSCK_MESSAGE_TABLE_END

		/// \brief Builds the closed `<msg-id>=ignore` list Git is given.
		[[nodiscard]] auto ignored_fsck_message_policy(
			const application::git_installation& aInstallation) -> std::string
		{
			std::string policy;
			for (const auto& message : fsck_messages) {
				if (
					(message.Severity != fsck_severity::warn
					 && message.Severity != fsck_severity::info)
					|| !knows_fsck_message(aInstallation, message)) {
					continue;
				}
				if (!policy.empty()) {
					policy.push_back(',');
				}
				policy.append(message.Id);
				policy.append("=ignore");
			}
			return policy;
		}

		/// \brief Names the fsck message class an `index-pack` refusal reported.
		///
		/// \details Git writes one `error: object <oid>: <msg-id>: <text>` line
		/// per refused object. Only the identifier is taken, and only when the
		/// table above already contains it, so the returned text is always one of
		/// this adapter's own fixed names and never a path, an object name, or
		/// anything else the pack's author chose (BPR-0852's rule). An
		/// unrecognized refusal names nothing and stays a plain nonzero exit.
		[[nodiscard]] auto refused_fsck_message(
			const std::string_view aDiagnostic) -> std::string_view
		{
			constexpr std::string_view reported{ "error: object " };
			for (std::size_t offset = 0U; offset < aDiagnostic.size();) {
				const auto ending = aDiagnostic.find('\n', offset);
				const auto line   = aDiagnostic.substr(
					offset,
					ending == std::string_view::npos ? ending : ending - offset);
				offset = ending == std::string_view::npos
					? aDiagnostic.size()
					: ending + 1U;
				if (!line.starts_with(reported)) {
					continue;
				}
				const auto named  = line.substr(reported.size());
				const auto object = named.find(": ");
				if (object == std::string_view::npos) {
					continue;
				}
				const auto identifier = named.substr(object + 2U);
				const auto terminator = identifier.find(':');
				if (terminator == std::string_view::npos) {
					continue;
				}
				const auto candidate = identifier.substr(0U, terminator);
				const auto known     = std::ranges::find(
					fsck_messages,
					candidate,
					&fsck_message::Id);
				if (known != fsck_messages.end()) {
					return known->Id;
				}
			}
			return { };
		}

#if defined(Q_OS_WIN)
		using launch_restriction = bpr::platform::windows_standard_handles::launch_restriction;

		/// \brief Starts an unguarded Git with exactly its three standard handles.
		///
		/// \details [[BPR-1104]], [[BPR-1115]]. The platform target's launch
		/// restriction: the Windows counterpart of the `CloseFileDescriptors`
		/// flag every Unix launch sets, and the rule the supervisor already
		/// applies to a guarded Git. Qt creates the child with handle inheritance
		/// on and no list, so without one Git inherited every inheritable handle
		/// this process held at that instant, and kept it until it exited. On the
		/// Windows station a C runtime stream reading one epoch's pack spool was
		/// inherited by the `index-pack` of another, and the spool's exclusive
		/// open and its removal were refused (`ERROR_SHARING_VIOLATION`) for as
		/// long as that Git ran.
		///
		/// A launch whose list cannot be built is refused by process creation
		/// itself: no Git is created, and the start fails as `process_start`.
		/// \p aInheritance must outlive the start.
		void restrict_to_standard_handles(
			QProcess&                                     aProcess,
			launch_restriction&                           aInheritance,
			[[maybe_unused]] const std::filesystem::path& aIsolation)
		{
	#if defined(BPR_INSTALLED_GIT_PROCESS_FAULT_INJECTION)
			// The contract's seam for the refusal: withholding the standard error
			// handle, as a null standard handle would, leaves the list unbuildable.
			std::error_code markerError;
			if (std::filesystem::exists(aIsolation / "inject-standard-handle-list-failure", markerError) && !markerError) {
				aProcess.setCreateProcessArgumentsModifier([&aInheritance](QProcess::CreateProcessArguments* const aArguments) {
					aArguments->startupInfo->hStdError = nullptr;
					aInheritance.apply(aArguments->startupInfo, aArguments->flags, aArguments->inheritHandles);
				});
				return;
			}
	#endif
			aProcess.setCreateProcessArgumentsModifier([&aInheritance](QProcess::CreateProcessArguments* const aArguments) {
				aInheritance.apply(aArguments->startupInfo, aArguments->flags, aArguments->inheritHandles);
			});
		}
#endif

		// The supervisor, rather than Git, retains the journal lock. Git may
		// close inherited descriptors or leave descendants behind when it exits.
		struct git_workspace_lifetime
		{
			enum class start_state : std::uint8_t {
				pending,
				started,
				failed,
			};

			bool Supervised = false;
#if defined(Q_OS_UNIX)
			std::array<int, 2> Channel{ -1, -1 };
			int                Guard = -1;
			static void        close_descriptor(int& aDescriptor) noexcept
			{
				if (aDescriptor >= 0) {
					static_cast<void>(::close(aDescriptor));
					aDescriptor = -1;
				}
			}
#elif defined(Q_OS_WIN)
			// [[BPR-0622]]. A LockFileEx lock belongs to the process that took it,
			// so the bundled supervisor takes its own before it creates Git; this
			// process keeps a shared lock only for this execution. The supervisor
			// creates Git suspended inside its own kill-on-close job and reports
			// before Git runs, so no Git write precedes job assignment.
			static constexpr DWORD                  lifetime_pipe_bytes = 256U * 1024U;
			adapters::agent::detail::windows_handle Guard;
			adapters::agent::detail::windows_handle LifetimeOwner;
			adapters::agent::detail::windows_handle LifetimeChild;
			adapters::agent::detail::windows_handle ReportOwner;
			adapters::agent::detail::windows_handle ReportChild;
			std::wstring                            GuardPath;
			std::array<std::uint64_t, 4U>           GuardIdentity{ };
			std::wstring                            SupervisorPath;
			std::wstring                            SupervisorCommand;
			std::wstring                            GitExecutable;
			std::wstring                            GitCommand;
			std::wstring                            GitWorkingDirectory;
			std::wstring                            SupervisorDirectory;
			std::vector<BYTE>                       AttributeBuffer;
			LPPROC_THREAD_ATTRIBUTE_LIST            Attributes = nullptr;
			std::vector<HANDLE>                     Inherited;
			STARTUPINFOEXW                          Startup{ };
			bool                                    Redirected           = false;
			bool                                    SpecificationWritten = false;
			start_state                             Start                = start_state::pending;

			[[nodiscard]] static auto make_pipe(
				adapters::agent::detail::windows_handle& aOwner,
				adapters::agent::detail::windows_handle& aChild,
				const bool                               aOwnerWrites,
				const DWORD                              aBytes) noexcept -> bool
			{
				auto attributes           = SECURITY_ATTRIBUTES{ };
				attributes.nLength        = sizeof(attributes);
				attributes.bInheritHandle = TRUE;
				auto read                 = HANDLE{ nullptr };
				auto write                = HANDLE{ nullptr };
				if (::CreatePipe(&read, &write, &attributes, aBytes) == FALSE) {
					return false;
				}
				aOwner.reset(aOwnerWrites ? write : read);
				aChild.reset(aOwnerWrites ? read : write);
				return ::SetHandleInformation(aOwner.get(), HANDLE_FLAG_INHERIT, 0U) != FALSE;
			}

			[[nodiscard]] auto write_value(const void* const aData, const DWORD aBytes) const noexcept -> bool
			{
				auto written = DWORD{ 0U };
				while (written < aBytes) {
					auto count = DWORD{ 0U };
					if (::WriteFile(LifetimeOwner.get(), static_cast<const char*>(aData) + written, aBytes - written, &count, nullptr) == FALSE || count == 0U) {
						return false;
					}
					written += count;
				}
				return true;
			}

			[[nodiscard]] auto write_string(const std::wstring& aValue) const noexcept -> bool
			{
				const auto length = static_cast<DWORD>(aValue.size());
				return !aValue.empty() && aValue.size() <= 32'767U
					&& write_value(&length, sizeof(length))
					&& write_value(aValue.data(), length * static_cast<DWORD>(sizeof(wchar_t)));
			}

			/// Replaces the Git launch Qt prepared with the supervisor's, keeping
			/// Git's exact command line for the specification. A failure still
			/// starts the supervisor, with arguments it refuses, so Git never runs
			/// outside it.
			void redirect(QProcess::CreateProcessArguments* const aArguments) noexcept
			{
				try {
					Supervised           = true;
					GitCommand           = aArguments->arguments != nullptr ? std::wstring{ aArguments->arguments } : std::wstring{ };
					GitWorkingDirectory  = aArguments->currentDirectory != nullptr ? std::wstring{ aArguments->currentDirectory } : std::wstring{ };
					const auto& original = *aArguments->startupInfo;
					Inherited.clear();
					for (const auto handle : { original.hStdInput, original.hStdOutput, original.hStdError, LifetimeChild.get(), ReportChild.get() }) {
						if (handle == nullptr || handle == INVALID_HANDLE_VALUE) {
							throw std::runtime_error{ "supervisor handle" };
						}
						if (std::ranges::find(Inherited, handle) == Inherited.end()) {
							Inherited.push_back(handle);
						}
					}
					auto size = SIZE_T{ 0U };
					static_cast<void>(::InitializeProcThreadAttributeList(nullptr, 1U, 0U, &size));
					AttributeBuffer.assign(size, BYTE{ 0U });
					const auto list = static_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(static_cast<void*>(AttributeBuffer.data()));
					if (size == 0U || ::InitializeProcThreadAttributeList(list, 1U, 0U, &size) == FALSE) {
						throw std::runtime_error{ "supervisor attributes" };
					}
					Attributes = list;
					if (GitCommand.empty() || GitWorkingDirectory.empty()
						|| ::UpdateProcThreadAttribute(Attributes, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, Inherited.data(), Inherited.size() * sizeof(HANDLE), nullptr, nullptr) == FALSE) {
						throw std::runtime_error{ "supervisor handle list" };
					}
					Startup                 = STARTUPINFOEXW{ };
					Startup.StartupInfo     = original;
					Startup.StartupInfo.cb  = sizeof(Startup);
					Startup.lpAttributeList = Attributes;
					aArguments->startupInfo = &Startup.StartupInfo;
					aArguments->flags |= EXTENDED_STARTUPINFO_PRESENT;
					aArguments->inheritHandles   = true;
					aArguments->applicationName  = SupervisorPath.c_str();
					aArguments->arguments        = SupervisorCommand.data();
					aArguments->currentDirectory = SupervisorDirectory.c_str();
					Redirected                   = true;
				} catch (...) {
					// The supervisor with no owner arguments exits at once.
					SupervisorCommand           = L"\"" + SupervisorPath + L"\"";
					aArguments->applicationName = SupervisorPath.c_str();
					aArguments->arguments       = SupervisorCommand.data();
					aArguments->inheritHandles  = false;
					Redirected                  = false;
				}
			}
#endif
			void close_owner() noexcept
			{
#if defined(Q_OS_UNIX)
				close_descriptor(Channel[0]);
#elif defined(Q_OS_WIN)
				LifetimeOwner.reset();
#endif
			}
			void close_child() noexcept
			{
#if defined(Q_OS_UNIX)
				close_descriptor(Channel[1]);
				close_descriptor(Guard);
#elif defined(Q_OS_WIN)
				LifetimeChild.reset();
				ReportChild.reset();
#endif
			}
			~git_workspace_lifetime()
			{
				close_owner();
				close_child();
#if defined(Q_OS_WIN)
				if (Attributes != nullptr) {
					::DeleteProcThreadAttributeList(Attributes);
				}
#endif
			}

			/// Unix learns of a failed start as the supervisor's exit. Windows
			/// sends the launch specification and waits for the supervisor's
			/// report that Git is assigned to its job and resumed.
			[[nodiscard]] auto poll_start() noexcept -> start_state
			{
#if defined(Q_OS_WIN)
				if (Start != start_state::pending) {
					return Start;
				}
				if (!Redirected) {
					return Start = start_state::failed;
				}
				if (!SpecificationWritten) {
					SpecificationWritten       = true;
					const auto magic           = DWORD{ 0x53525042U };
					const auto version         = DWORD{ 2U };
					const auto flags           = DWORD{ 1U };
					const auto specificationOk = write_value(&magic, sizeof(magic))
						&& write_value(&version, sizeof(version))
						&& write_value(&flags, sizeof(flags))
						&& write_string(GitExecutable)
						&& write_string(GitCommand)
						&& write_string(GitWorkingDirectory)
						&& write_string(GuardPath)
						&& write_value(GuardIdentity.data(), static_cast<DWORD>(sizeof(GuardIdentity)));
					if (!specificationOk) {
						return Start = start_state::failed;
					}
				}
				auto available = DWORD{ 0U };
				if (::PeekNamedPipe(ReportOwner.get(), nullptr, 0U, nullptr, &available, nullptr) == FALSE) {
					return Start = start_state::failed;
				}
				if (available < sizeof(std::int32_t)) {
					return start_state::pending;
				}
				auto report = std::int32_t{ -1 };
				auto count  = DWORD{ 0U };
				if (::ReadFile(ReportOwner.get(), &report, sizeof(report), &count, nullptr) == FALSE || count != sizeof(report)) {
					return Start = start_state::failed;
				}
				return Start = report == 0 ? start_state::started : start_state::failed;
#else
				return start_state::started;
#endif
			}
			[[nodiscard]] auto prepare(QProcess&                                          aProcess,
									   const application::agent_workspace_lifetime_guard& aGuard) -> bool
			{
#if defined(Q_OS_UNIX)
				const auto path = std::filesystem::path{ aGuard.Path };
				if (aGuard.Path.empty() || aGuard.Path.size() > 4096U
					|| aGuard.Path.find('\0') != std::string::npos
					|| !path.is_absolute() || canonical_existing(path) != path) {
					return false;
				}
				const auto opened = ::open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
				if (opened < 0) {
					return false;
				}
				Guard = ::fcntl(opened, F_DUPFD_CLOEXEC, 5);
				static_cast<void>(::close(opened));
				struct stat original{ }, named{ };
				if (Guard < 0 || ::fstat(Guard, &original) != 0
					|| !S_ISREG(original.st_mode) || original.st_uid != ::geteuid()
					|| (original.st_mode & static_cast<mode_t>(S_IRWXG | S_IRWXO)) != 0 || original.st_nlink != 1
					// [[BPR-2118]]. The journal's durable identity, as the
					// ownership journal records it.
					|| bpr::platform::durable_volume_identity::of_descriptor(Guard, 1U) != aGuard.FileIdentity
					|| ::flock(Guard, LOCK_SH | LOCK_NB) != 0
					|| ::lstat(path.c_str(), &named) != 0 || named.st_dev != original.st_dev || named.st_ino != original.st_ino
					|| ::socketpair(AF_UNIX, SOCK_STREAM, 0, Channel.data()) != 0
					|| ::fcntl(Channel[0], F_SETFD, FD_CLOEXEC) != 0
					|| ::fcntl(Channel[1], F_SETFD, FD_CLOEXEC) != 0) {
					return false;
				}
				const auto channel = Channel[1];
				const auto guard   = Guard;
				aProcess.setChildProcessModifier([started = &aProcess, channel, guard] {
					static_cast<void>(::umask(S_IRWXG | S_IRWXO));
					if (::dup2(channel, 3) < 0 || ::fcntl(3, F_SETFD, 0) != 0
						|| ::dup2(guard, 4) < 0 || ::fcntl(4, F_SETFD, 0) != 0) {
						started->failChildProcessModifier("Git workspace lifetime", errno);
					}
					// [[BPR-1252]]. After the two inherited descriptors exist,
					// so the bound counts them.
					bpr::platform::unix_descriptor_sweep::bound();
				});
				aProcess.setUnixProcessParameters({
					.flags = QProcess::UnixProcessFlag::CloseFileDescriptors
						| QProcess::UnixProcessFlag::DisableCoreDumps
						| QProcess::UnixProcessFlag::ResetSignalHandlers
						| QProcess::UnixProcessFlag::CreateNewSession,
					.lowestFileDescriptorToClose = 5,
				});
				auto arguments = aProcess.arguments();
				arguments.prepend(aProcess.program());
				arguments.prepend("--workspace-lease");
	#ifdef BPR_AGENT_SUPERVISOR_EXECUTABLE
				aProcess.setProgram(QString::fromUtf8(BPR_AGENT_SUPERVISOR_EXECUTABLE));
	#else
				aProcess.setProgram(QCoreApplication::applicationDirPath() + "/better_pull_review_agent_supervisor");
	#endif
				aProcess.setArguments(arguments);
				Supervised = true;
				return true;
#elif defined(Q_OS_WIN)
				const auto path = std::filesystem::path{ std::u8string{ aGuard.Path.begin(), aGuard.Path.end() } };
				if (aGuard.Path.empty() || aGuard.Path.size() > 4096U
					|| aGuard.Path.find('\0') != std::string::npos || !path.is_absolute()) {
					return false;
				}
				// The guard opens without following a reparse point and binds the
				// recorded identity and the private descriptor on the handle.
				GuardPath     = path.wstring();
				GuardIdentity = aGuard.FileIdentity;
				Guard         = adapters::agent::detail::open_windows_workspace_guard(GuardPath, GuardIdentity, adapters::agent::detail::windows_guard_lock::shared);
				if (!Guard || !make_pipe(LifetimeOwner, LifetimeChild, true, lifetime_pipe_bytes)
					|| !make_pipe(ReportOwner, ReportChild, false, 0U)) {
					return false;
				}
	#ifdef BPR_AGENT_SUPERVISOR_EXECUTABLE
				SupervisorPath = std::filesystem::path{ BPR_AGENT_SUPERVISOR_EXECUTABLE }.make_preferred().wstring();
	#else
				SupervisorPath = std::filesystem::path{ (QCoreApplication::applicationDirPath() + "/better_pull_review_agent_supervisor.exe").toStdWString() }.make_preferred().wstring();
	#endif
				SupervisorDirectory = std::filesystem::path{ SupervisorPath }.parent_path().wstring();
				GitExecutable       = std::filesystem::path{ aProcess.program().toStdWString() }.make_preferred().wstring();
				SupervisorCommand   = L"\"" + SupervisorPath + L"\" --workspace-owner "
					+ std::to_wstring(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(LifetimeChild.get()))) + L" "
					+ std::to_wstring(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(ReportChild.get())));
				if (GitExecutable.empty() || SupervisorDirectory.empty() || GitExecutable.find(L'"') != std::wstring::npos || SupervisorPath.find(L'"') != std::wstring::npos) {
					return false;
				}
				// Supervised is set only once the launch is redirected, so a start
				// that bypassed the modifier is refused rather than run unguarded.
				aProcess.setCreateProcessArgumentsModifier([this](QProcess::CreateProcessArguments* const aArguments) {
					redirect(aArguments);
				});
				return true;
#else
				static_cast<void>(aProcess);
				static_cast<void>(aGuard);
				return false;
#endif
			}
		};

		[[nodiscard]] auto await_supervisor(QProcess& aProcess) -> bool
		{
			// The owner channel has closed. Never kill the lock-holding helper:
			// even after our bounded wait expires it must retain exclusion until
			// it can stop and reap Git. The worker quarantines an unreaped helper.
			return aProcess.state() == QProcess::NotRunning
				|| aProcess.waitForFinished(static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(reap_timeout).count()));
		}

		struct process_execution
		{
			process_result            Result;
			std::unique_ptr<QProcess> AwaitingReap;
			qint64                    ProcessGroupId = 0;
			bool                      Supervised     = false;
		};

		/// \brief Kills Git's tree, its Windows job first, and reaps it.
		[[nodiscard]] auto kill_and_reap(
			QProcess&    aProcess,
			windows_job& aJob,
			qint64       aProcessGroupId) -> bool
		{
			return process_support::kill_process_group_and_reap(
				aProcess,
				aProcessGroupId,
				reap_timeout,
				[&aJob](QProcess& aChild, const qint64 aGroup) {
					aJob.terminate();
					process_support::kill_process_tree(aChild, aGroup);
				});
		}

		struct runner_configuration
		{
			std::filesystem::path                           Executable;
			std::filesystem::path                           WorkingDirectory;
			std::filesystem::path                           Home;
			std::filesystem::path                           Xdg;
			std::filesystem::path                           Temporary;
			std::filesystem::path                           SystemConfig;
			std::filesystem::path                           GlobalConfig;
			std::filesystem::path                           Attributes;
			std::filesystem::path                           Templates;
			std::filesystem::path                           Hooks;
			std::optional<std::filesystem::path>            ExecPath;
			std::optional<std::filesystem::path>            WindowsSystemRoot;
			std::shared_ptr<application::insights_observer> Insights;
		};

		[[nodiscard]] auto process_environment(
			const runner_configuration& aConfiguration)
			-> QProcessEnvironment
		{
			QProcessEnvironment environment;
			const auto          insert =
				[&environment](
					const std::string_view       aName,
					const std::filesystem::path& aValue) {
					QString decodedName;
					QString decodedValue;
					if (
						!decode_text(aName, decodedName)
						|| !decode_text(path_text(aValue), decodedValue)) {
						return false;
					}
					environment.insert(decodedName, decodedValue);
					return true;
				};
			const auto insertText =
				[&environment](
					const std::string_view aName,
					const std::string_view aValue) {
					QString decodedName;
					QString decodedValue;
					if (
						!decode_text(aName, decodedName)
						|| !decode_text(aValue, decodedValue)) {
						return false;
					}
					environment.insert(decodedName, decodedValue);
					return true;
				};

			if (
				!insert("HOME", aConfiguration.Home)
				|| !insert("XDG_CONFIG_HOME", aConfiguration.Xdg)
				|| !insert("TMPDIR", aConfiguration.Temporary)
				|| !insert("TMP", aConfiguration.Temporary)
				|| !insert("TEMP", aConfiguration.Temporary)
				|| !insert("GIT_CONFIG_SYSTEM", aConfiguration.SystemConfig)
				|| !insert("GIT_CONFIG_GLOBAL", aConfiguration.GlobalConfig)
				|| !insert("GIT_ATTR_SYSTEM", aConfiguration.Attributes)
				|| !insert("GIT_TEMPLATE_DIR", aConfiguration.Templates)
				|| !insertText("GIT_CONFIG_NOSYSTEM", "1")
				|| !insertText("GIT_ATTR_NOSYSTEM", "1")
				|| !insertText("GIT_TERMINAL_PROMPT", "0")
				|| !insertText("GIT_NO_REPLACE_OBJECTS", "1")
				|| !insertText("GIT_NO_LAZY_FETCH", "1")
				|| !insertText("GIT_OPTIONAL_LOCKS", "0")
				|| !insertText("GIT_FLUSH", "1")
				|| !insertText("LC_ALL", "C")
				|| !insertText("LANG", "C")) {
				return { };
			}

			const auto executableParent = aConfiguration.Executable.parent_path();
			auto       searchPath       = executableParent;
			if (aConfiguration.ExecPath.has_value()) {
				if (!insert("GIT_EXEC_PATH", *aConfiguration.ExecPath)) {
					return { };
				}
				searchPath = *aConfiguration.ExecPath;
				if (executableParent != searchPath) {
					searchPath +=
#if defined(Q_OS_WIN)
						";";
#else
						":";
#endif
					searchPath += executableParent;
				}
			}
			if (!insert("PATH", searchPath)) {
				return { };
			}
#if defined(Q_OS_WIN)
			if (
				!aConfiguration.WindowsSystemRoot.has_value()
				|| !insert(
					"SystemRoot",
					*aConfiguration.WindowsSystemRoot)) {
				return { };
			}
#endif
			return environment;
		}

		[[nodiscard]] auto decode_arguments(
			const process_request& aRequest,
			QStringList&           aArguments) -> bool
		{
			if (aRequest.Arguments.empty() || aRequest.Arguments.size() > 64U) {
				return false;
			}
			for (const auto& argument : aRequest.Arguments) {
				if (
					argument.empty() || argument.size() > 4096U
					|| argument.find('\0') != std::string::npos) {
					return false;
				}
				QString decoded;
				if (!decode_text(argument, decoded)) {
					return false;
				}
				aArguments.push_back(std::move(decoded));
			}
			return true;
		}

		[[nodiscard]] auto failed_execution(
			std::unique_ptr<QProcess>& aProcess,
			windows_job&               aJob,
			const qint64               aProcessGroupId,
			git_process_error          aFailure,
			git_workspace_lifetime&    aLifetime) -> process_execution
		{
			aLifetime.close_owner();
			if (aLifetime.Supervised ? await_supervisor(*aProcess) : kill_and_reap(*aProcess, aJob, aProcessGroupId)) {
				return {
					.Result         = std::unexpected{ std::move(aFailure) },
					.AwaitingReap   = nullptr,
					.ProcessGroupId = 0,
				};
			}
			static_cast<void>(QObject::disconnect(aProcess.get(), nullptr, aProcess.get(), nullptr));
			return {
				.Result         = std::unexpected{ git_process_failure::reap_failure },
				.AwaitingReap   = std::move(aProcess),
				.ProcessGroupId = aProcessGroupId,
				.Supervised     = aLifetime.Supervised,
			};
		}

		[[nodiscard]] auto execute_process(
			const runner_configuration& aConfiguration,
			const process_request&      aRequest,
			const std::stop_token       aStop,
			const std::atomic_bool&     aShutdownRequested,
			const clock::time_point     aDeadline) -> process_execution
		{
			const auto canonicalExecutable = canonical_existing(aConfiguration.Executable);
			if (
				!canonicalExecutable.has_value()
				|| *canonicalExecutable != aConfiguration.Executable
				|| !regular_executable(*canonicalExecutable)
				|| !canonical_existing(
						aConfiguration.WorkingDirectory)
						.has_value()
				|| !empty_private_directory(aConfiguration.Templates)
				|| !empty_private_directory(aConfiguration.Hooks)
				|| (aConfiguration.ExecPath.has_value()
					&& canonical_existing(*aConfiguration.ExecPath)
						!= aConfiguration.ExecPath)) {
				return {
					.Result = std::unexpected{
						git_process_failure::invalid_configuration },
					.AwaitingReap   = nullptr,
					.ProcessGroupId = 0,
				};
			}
			QString     executable;
			QString     workingDirectory;
			QStringList arguments;
			auto        environment = process_environment(aConfiguration);
			for (const auto& [name, value] : aRequest.Environment) {
				QString decodedName;
				QString decodedValue;
				if (!decode_text(name, decodedName) || !decode_text(value, decodedValue) || environment.contains(decodedName)) {
					environment = QProcessEnvironment{ };
					break;
				}
				environment.insert(decodedName, decodedValue);
			}
			if (
				!decode_text(path_text(aConfiguration.Executable), executable)
				|| !decode_text(
					path_text(aConfiguration.WorkingDirectory),
					workingDirectory)
				|| !decode_arguments(aRequest, arguments)
				|| environment.isEmpty()) {
				return {
					.Result = std::unexpected{
						git_process_failure::invalid_configuration },
					.AwaitingReap   = nullptr,
					.ProcessGroupId = 0,
				};
			}
			if (
				aStop.stop_requested()
				|| aShutdownRequested.load(std::memory_order_acquire)) {
				return {
					.Result         = std::unexpected{ git_process_failure::cancelled },
					.AwaitingReap   = nullptr,
					.ProcessGroupId = 0,
				};
			}

			qint64                 processGroupId = 0;
			auto                   process        = std::make_unique<QProcess>();
			windows_job            job;
			git_workspace_lifetime lifetime;
#if defined(Q_OS_WIN)
			launch_restriction inheritance;
#endif
			try {
				process->setProgram(executable);
				process->setArguments(arguments);
				process->setProcessEnvironment(environment);
				process->setWorkingDirectory(workingDirectory);
				process->setProcessChannelMode(QProcess::SeparateChannels);
				process->setInputChannelMode(QProcess::ManagedInputChannel);
#if defined(Q_OS_UNIX)
				process->setUnixProcessParameters(
					QProcess::UnixProcessFlag::CloseFileDescriptors
					| QProcess::UnixProcessFlag::DisableCoreDumps
					| QProcess::UnixProcessFlag::ResetSignalHandlers
					| QProcess::UnixProcessFlag::CreateNewSession);
				process->setChildProcessModifier(
					[] {
						static_cast<void>(::umask(S_IRWXG | S_IRWXO));
						// [[BPR-1252]]. Git runs once per command, so its
						// sweep must not cost one call per allowed descriptor.
						bpr::platform::unix_descriptor_sweep::bound();
					});
#endif
				if (aRequest.WorkspaceGuard && !lifetime.prepare(*process, *aRequest.WorkspaceGuard)) {
					return failed_execution(process, job, processGroupId, git_process_failure::invalid_configuration, lifetime);
				}
#if defined(Q_OS_WIN)
				if (!aRequest.WorkspaceGuard) {
					// [[BPR-1265]]. The job exists before the launch, and the
					// launch names it, so Git is created inside it.
					if (!job.create()) {
						return failed_execution(process, job, processGroupId, git_process_failure::process_start, lifetime);
					}
					inheritance.place_in_job(job.native());
					restrict_to_standard_handles(*process, inheritance, aConfiguration.Home.parent_path());
				}
#endif
				QObject::connect(
					process.get(),
					&QProcess::started,
					process.get(),
					[processPointer = process.get(),
					 &processGroupId]() noexcept {
						processGroupId = processPointer->processId();
					},
					Qt::DirectConnection);
				QObject::connect(process.get(), &QProcess::started, process.get(), [processPointer = process.get(), insights = aConfiguration.Insights, supervised = lifetime.Supervised]() noexcept {
						try {
							if (insights) {
								const auto capture = application::capture_insights_child(insights,1);
								process_support::observe_reaped_cpu(*processPointer,[capture,supervised](auto aCpu) { capture.record(supervised ? std::nullopt : aCpu); });
							}
						} catch (...) {} }, Qt::DirectConnection);
				QObject::connect(
					process.get(),
					&QProcess::finished,
					process.get(),
					[&processGroupId, supervised = lifetime.Supervised](
						const int,
						const QProcess::ExitStatus) noexcept {
						if (!supervised) {
							kill_process_group(processGroupId);
						}
					},
					Qt::DirectConnection);

				std::string standardOutput;
				standardOutput.reserve(std::min<std::size_t>(aRequest.StandardOutputLimit, 64U * 1024U));
				std::string standardError;
				std::size_t standardOutputBytes = 0U;
				std::size_t standardErrorBytes  = 0U;
				const auto  drainStreams =
					[&]() -> std::optional<git_process_failure> {
					if (
						const auto failure = drain_channel(
							*process,
							process_stream::standard_output,
							aRequest.StandardOutputLimit,
							standardOutputBytes,
							&standardOutput);
						failure.has_value()) {
						return failure;
					}
					if (
						const auto failure = drain_channel(
							*process,
							process_stream::standard_error,
							standard_error_limit,
							standardErrorBytes,
							&standardError);
						failure.has_value()) {
						return failure;
					}
					process->setReadChannel(QProcess::StandardOutput);
					return std::nullopt;
				};
				const auto terminalFailure =
					[&]() -> std::optional<git_process_failure> {
					if (
						aStop.stop_requested()
						|| aShutdownRequested.load(std::memory_order_acquire)) {
						return git_process_failure::cancelled;
					}
					if (clock::now() >= aDeadline) {
						return git_process_failure::timeout;
					}
					return std::nullopt;
				};
				const auto failed =
					[&](git_process_error aFailure)
					-> process_execution {
					std::fill(
						standardOutput.begin(),
						standardOutput.end(),
						'\0');
					standardOutput.clear();
					std::fill(
						standardError.begin(),
						standardError.end(),
						'\0');
					standardError.clear();
					return failed_execution(
						process,
						job,
						processGroupId,
						std::move(aFailure), lifetime);
				};

				const auto startDeadline = std::min(aDeadline, clock::now() + start_timeout);
				process->start();
				lifetime.close_child();
				for (;;) {
					if (const auto failure = terminalFailure(); failure.has_value()) {
						return failed(*failure);
					}
					if (clock::now() >= startDeadline) {
						return failed(git_process_failure::process_start);
					}
					if (process->waitForStarted(
							wait_milliseconds(startDeadline))) {
						break;
					}
					if (process->state() == QProcess::NotRunning) {
						if (
							process->error()
							== QProcess::FailedToStart) {
							return failed(
								git_process_failure::process_start);
						}
						break;
					}
				}
				processGroupId = resolve_process_group(*process, 0);
#if defined(Q_OS_WIN)
				// A list that could not be built never gets here: process creation
				// refused the start. This catches a child created without the
				// restriction all the same, by a Qt that never called the modifier
				// or a process creation that accepted the refused flags. It must
				// not run.
				if (!aRequest.WorkspaceGuard && !inheritance.placed_in_job()) {
					return failed(git_process_failure::process_start);
				}
	#if defined(BPR_INSTALLED_GIT_PROCESS_FAULT_INJECTION)
				// [[BPR-1265]]. The contract's seam for the race: a slow parent
				// reaches the job check after a quick Git has already exited.
				if (std::error_code delayError; std::filesystem::exists(aConfiguration.Home.parent_path() / "inject-delay-before-job-check", delayError) && !delayError) {
					std::this_thread::sleep_for(std::chrono::milliseconds{ 1000 });
				}
	#endif
#endif
				if (aRequest.WorkspaceGuard) {
					// The supervisor owns Git's lifetime; attaching it to this
					// process's kill-on-close job would end it with this process.
					if (!lifetime.Supervised) {
						return failed(git_process_failure::process_start);
					}
					for (;;) {
						const auto start = lifetime.poll_start();
						if (start == git_workspace_lifetime::start_state::started) {
							break;
						}
						if (start == git_workspace_lifetime::start_state::failed || clock::now() >= startDeadline) {
							return failed(git_process_failure::process_start);
						}
						if (const auto failure = terminalFailure(); failure.has_value()) {
							return failed(*failure);
						}
						std::this_thread::sleep_for(wait_slice);
					}
				} else if (
					process->state() != QProcess::NotRunning
					&& !job.holds(process->processId())) {
					return failed(git_process_failure::process_start);
				}

				private_input_file inputFile;
				const char*        memoryData = nullptr;
				std::uint64_t      inputSize  = 0U;
				if (const auto* memory = std::get_if<memory_input>(&aRequest.Input)) {
					memoryData = memory->Bytes.data();
					inputSize  = memory->Bytes.size();
				} else {
					const auto& file = std::get<file_input>(aRequest.Input);
					if (
						!inputFile.open(file.Path, file.Bytes)) {
						return failed(git_process_failure::standard_input);
					}
					inputSize = file.Bytes;
				}

				std::array<char, input_chunk_bytes> inputBuffer{ };
				std::uint64_t                       inputOffset         = 0U;
				std::size_t                         bufferedInputOffset = 0U;
				std::size_t                         bufferedInputSize   = 0U;
				bool                                inputClosed         = false;
				while (process->state() != QProcess::NotRunning) {
					if (
						inputOffset < inputSize
						&& process->bytesToWrite()
							<= maximum_pending_input_bytes) {
						const auto remaining = inputSize - inputOffset;
						auto       requested = std::min<std::uint64_t>(
							input_chunk_bytes,
							remaining);
						const char* bytes = nullptr;
						if (memoryData != nullptr) {
							bytes = memoryData + inputOffset;
						} else {
							if (bufferedInputOffset == bufferedInputSize) {
								const auto received = inputFile.read(
									std::span{ inputBuffer }.first(
										static_cast<std::size_t>(requested)));
								if (
									!received.has_value()
									|| *received == 0U) {
									return failed(
										git_process_failure::standard_input);
								}
								bufferedInputOffset = 0U;
								bufferedInputSize   = *received;
							}
							requested = bufferedInputSize - bufferedInputOffset;
							bytes     = inputBuffer.data() + bufferedInputOffset;
						}
						const auto accepted = process->write(
							bytes,
							static_cast<qint64>(requested));
						if (accepted < 0) {
							return failed(
								git_process_failure::standard_input);
						}
						inputOffset += static_cast<std::uint64_t>(accepted);
						if (memoryData == nullptr) {
							bufferedInputOffset += static_cast<std::size_t>(accepted);
						}
					}
					if (
						inputOffset == inputSize && !inputClosed) {
						process->closeWriteChannel();
						inputClosed = true;
					}
					if (const auto failure = drainStreams(); failure.has_value()) {
						return failed(*failure);
					}
					if (const auto failure = terminalFailure(); failure.has_value()) {
						return failed(*failure);
					}
					process->setReadChannel(QProcess::StandardOutput);
					static_cast<void>(process->waitForReadyRead(
						wait_milliseconds(aDeadline)));
					if (process->bytesToWrite() > 0) {
						static_cast<void>(
							process->waitForBytesWritten(0));
					}
				}
				if (const auto failure = drainStreams(); failure.has_value()) {
					return failed(*failure);
				}
				if (!lifetime.Supervised) {
					kill_process_group(processGroupId);
				}
				if (inputOffset != inputSize) {
					return failed(git_process_failure::standard_input);
				}
				if (process->exitStatus() == QProcess::CrashExit) {
					return failed(git_process_failure::process_crashed);
				}
				const auto exitCode = process->exitCode();
				if (
					exitCode != 0
					&& !(aRequest.AllowExitOne && exitCode == 1)) {
					auto diagnostic = redacted_diagnostic(standardError);
					if (aRequest.SummarizeFailedOutput != nullptr && !standardOutput.empty()) {
						diagnostic = with_output_summary(
							std::move(diagnostic),
							aRequest.SummarizeFailedOutput(standardOutput));
					}
					return failed(
						git_process_error{
							git_process_failure::nonzero_exit,
							std::move(diagnostic) });
				}
				// An accepted exit that wrote to standard error is malformed output,
				// not an explanation, so it carries no retained text.
				if (standardErrorBytes != 0U && !aRequest.AllowStandardError) {
					return failed(git_process_failure::malformed_output);
				}
				return {
					.Result = process_success{
						.ExitCode       = exitCode,
						.StandardOutput = std::move(standardOutput),
					},
					.AwaitingReap   = nullptr,
					.ProcessGroupId = 0,
				};
			} catch (...) {
				return failed_execution(
					process,
					job,
					processGroupId,
					git_process_failure::process_start, lifetime);
			}
		}

		struct process_work_item
			: process_support::process_work_state<process_result>
		{
			process_request Request;
		};

		/// \brief What the shared lane runs for this runner ([[BPR-1436]]).
		struct process_lane_traits
		{
			using item      = process_work_item;
			using result    = process_result;
			using execution = process_execution;

			[[nodiscard]] static auto failure(
				const process_support::lane_failure aFailure) -> process_result
			{
				switch (aFailure) {
				case process_support::lane_failure::cancelled:
					return std::unexpected{ git_process_failure::cancelled };
				case process_support::lane_failure::timeout:
					return std::unexpected{ git_process_failure::timeout };
				case process_support::lane_failure::reap_failure:
					return std::unexpected{ git_process_failure::reap_failure };
				case process_support::lane_failure::start_failure:
					break;
				}
				return std::unexpected{ git_process_failure::process_start };
			}

			[[nodiscard]] auto execute(
				process_work_item&      aItem,
				const std::atomic_bool& aShutdownRequested) const -> process_execution
			{
				return execute_process(
					Configuration,
					aItem.Request,
					aItem.Stop,
					aShutdownRequested,
					aItem.Deadline);
			}

			/// \brief The bounded last attempt on a Git the launch could not reap.
			/// \details A supervised Git's helper is never killed: it keeps its
			/// exclusion until it has stopped and reaped Git itself.
			[[nodiscard]] static auto finish_reap(process_execution& aExecution) -> bool
			{
				if (aExecution.Supervised) {
					return await_supervisor(*aExecution.AwaitingReap);
				}
				return process_support::finish_background_reap(
					*aExecution.AwaitingReap,
					aExecution.ProcessGroupId,
					reap_timeout);
			}

			runner_configuration Configuration;
		};

		class process_worker final
		{
		public:
			explicit process_worker(runner_configuration aConfiguration)
				: Lane{ process_lane_traits{ .Configuration = std::move(aConfiguration) } }
			{
			}

			[[nodiscard]] auto submit(
				process_request       aRequest,
				const std::stop_token aStop) -> process_result
			{
				if (aStop.stop_requested()) {
					return std::unexpected{ git_process_failure::cancelled };
				}
				std::shared_ptr<process_work_item> item;
				try {
					item           = std::make_shared<process_work_item>();
					item->Request  = std::move(aRequest);
					item->Stop     = aStop;
					item->Deadline = clock::now() + item->Request.Timeout;
				} catch (...) {
					return std::unexpected{
						git_process_failure::process_start
					};
				}
				return Lane.submit(
					item,
					std::chrono::duration_cast<std::chrono::milliseconds>(reap_timeout));
			}

		private:
			process_support::serialized_process_lane<process_lane_traits> Lane;
		};

		[[nodiscard]] auto repository_config(
			const git_hash_algorithm aAlgorithm) -> std::string
		{
			auto result = std::string{
				"[core]\n"
				"\trepositoryformatversion = 0\n"
				"\tbare = true\n"
				"\tlogallrefupdates = false\n"
			};
			if (aAlgorithm == git_hash_algorithm::sha256) {
				result = "[core]\n"
						 "\trepositoryformatversion = 1\n"
						 "\tbare = true\n"
						 "\tlogallrefupdates = false\n"
						 "[extensions]\n"
						 "\tobjectformat = sha256\n";
			}
			return result;
		}

		[[nodiscard]] auto common_git_arguments(
			const std::filesystem::path& aRepository,
			const std::filesystem::path& aHooks) -> std::vector<std::string>
		{
			return {
				"-c",
				"core.fsync=all",
				"-c",
				"core.fsyncMethod=fsync",
				"-c",
				"core.hooksPath=" + path_text(aHooks),
				"-c",
				"core.fsmonitor=false",
				"-c",
				"credential.helper=",
				"-c",
				"credential.interactive=never",
				"-c",
				"protocol.allow=never",
				"-c",
				"protocol.file.allow=never",
				"-c",
				"protocol.http.allow=never",
				"-c",
				"protocol.https.allow=never",
				"-c",
				"protocol.ssh.allow=never",
				"-c",
				"protocol.git.allow=never",
				"-c",
				"protocol.ext.allow=never",
				"-c",
				"submodule.recurse=false",
				"-c",
				"diff.external=",
				"-c",
				"filter.lfs.required=false",
				"-c",
				"filter.lfs.smudge=",
				"-c",
				"filter.lfs.clean=",
				"-c",
				"gc.auto=0",
				"-c",
				"maintenance.auto=false",
				"--no-pager",
				"--no-replace-objects",
				"--git-dir=" + path_text(aRepository),
			};
		}

		/// Every NUL-delimited record from ls-files -v must describe a
		/// normal cached path. A skipped or assume-unchanged file can hide edits.
		[[nodiscard]] auto all_index_entries_checked(const std::string_view aListing) -> bool
		{
			for (std::size_t at = 0U; at < aListing.size();) {
				const auto end = aListing.find('\0', at);
				if (end == std::string_view::npos || end - at < 3U || aListing.substr(at, 2U) != "H ") {
					return false;
				}
				at = end + 1U;
			}
			return true;
		}

		[[nodiscard]] auto workspace_git_arguments(
			const std::filesystem::path& aWorkspace,
			const std::filesystem::path& aHooks) -> std::vector<std::string>
		{
			return {
				"-c",
				"core.fsync=all",
				"-c",
				"core.fsyncMethod=fsync",
				"-c",
				"core.hooksPath=" + path_text(aHooks),
				"-c",
				"core.fsmonitor=false",
				"-c",
				"credential.helper=",
				"-c",
				"credential.interactive=never",
				"-c",
				"protocol.allow=never",
				"-c",
				"protocol.file.allow=never",
				"-c",
				"protocol.http.allow=never",
				"-c",
				"protocol.https.allow=never",
				"-c",
				"protocol.ssh.allow=never",
				"-c",
				"protocol.git.allow=never",
				"-c",
				"protocol.ext.allow=never",
				"-c",
				"submodule.recurse=false",
				"-c",
				"diff.external=",
				"-c",
				"filter.lfs.required=false",
				"-c",
				"filter.lfs.smudge=",
				"-c",
				"filter.lfs.clean=",
				"-c",
				"gc.auto=0",
				"-c",
				"maintenance.auto=false",
				"--no-pager",
				"--no-replace-objects",
				// The repository and the work tree are named, never found:
				// `core.worktree` in the workspace's configuration, or a `.git`
				// that is a `gitdir:` file, cannot send a checkout elsewhere.
				"--git-dir=" + path_text(aWorkspace / ".git"),
				"--work-tree=" + path_text(aWorkspace),
				"-C",
				path_text(aWorkspace),
			};
		}

		/// \brief Command-scope configuration as Git's `GIT_CONFIG_COUNT`,
		/// `GIT_CONFIG_KEY_<n>` and `GIT_CONFIG_VALUE_<n>`: the scope of `-c`,
		/// without spending the runner's argument bound, and a key whose
		/// subsection holds `=` stays one key.
		[[nodiscard]] auto command_scope_environment(const std::vector<core::git_config_override>& aOverrides) -> std::vector<std::pair<std::string, std::string>>
		{
			auto result = std::vector<std::pair<std::string, std::string>>{ };
			result.reserve(1U + (2U * aOverrides.size()));
			result.emplace_back("GIT_CONFIG_COUNT", std::to_string(aOverrides.size()));
			for (auto index = std::size_t{ 0U }; index < aOverrides.size(); ++index) {
				result.emplace_back("GIT_CONFIG_KEY_" + std::to_string(index), aOverrides[index].Key);
				result.emplace_back("GIT_CONFIG_VALUE_" + std::to_string(index), aOverrides[index].Value);
			}
			return result;
		}

		[[nodiscard]] auto path_begins_with(
			const std::filesystem::path& aPath,
			const std::filesystem::path& aPrefix) noexcept -> bool
		{
			auto path   = aPath.begin();
			auto prefix = aPrefix.begin();
			for (; prefix != aPrefix.end(); ++prefix, ++path) {
				if (path == aPath.end() || *path != *prefix) {
					return false;
				}
			}
			return true;
		}

		template <typename... Arguments>
		auto append_arguments(
			std::vector<std::string>& aTarget,
			Arguments&&... aArguments) -> void
		{
			(aTarget.emplace_back(std::forward<Arguments>(aArguments)), ...);
		}

		[[nodiscard]] auto rename_no_replace(
			const std::filesystem::path& aSource,
			const std::filesystem::path& aDestination,
			std::error_code&             aError) noexcept -> bool
		{
			aError.clear();
#if defined(Q_OS_MACOS)
			if (
				::renamex_np(
					aSource.c_str(),
					aDestination.c_str(),
					RENAME_EXCL)
				== 0) {
				return true;
			}
			aError = std::error_code{ errno, std::generic_category() };
			return false;
#elif defined(Q_OS_LINUX) && defined(SYS_renameat2)
			if (
				::syscall(
					SYS_renameat2,
					AT_FDCWD,
					aSource.c_str(),
					AT_FDCWD,
					aDestination.c_str(),
					RENAME_NOREPLACE)
				== 0) {
				return true;
			}
			aError = std::error_code{ errno, std::generic_category() };
			return false;
#elif defined(Q_OS_LINUX)
			static_cast<void>(aSource);
			static_cast<void>(aDestination);
			aError = std::make_error_code(
				std::errc::operation_not_supported);
			return false;
#elif defined(Q_OS_WIN)
			if (
				MoveFileExW(
					aSource.c_str(),
					aDestination.c_str(),
					MOVEFILE_WRITE_THROUGH)
				!= 0) {
				return true;
			}
			aError = std::error_code{
				static_cast<int>(GetLastError()),
				std::system_category()
			};
			return false;
#else
			static_cast<void>(aSource);
			static_cast<void>(aDestination);
			aError = std::make_error_code(
				std::errc::operation_not_supported);
			return false;
#endif
		}

		[[nodiscard]] auto quarantine_and_remove_exact(
			std::filesystem::path&         aPath,
			const exact_artifact_identity& aExpected,
			const bool                     aRecursive) noexcept -> bool
		{
			try {
				std::random_device    random;
				constexpr std::size_t maximumQuarantineAttempts = 8U;
				for (
					std::size_t attempt = 0U;
					attempt < maximumQuarantineAttempts;
					++attempt) {
					if (exact_identity(aPath, aExpected.Kind) != aExpected) {
						return false;
					}
					std::array<std::uint8_t, 16U> nonce{ };
					for (auto& byte : nonce) {
						byte = static_cast<std::uint8_t>(random());
					}
					auto quarantine = aPath.parent_path()
						/ (".bpr-cleanup-" + lower_hex(nonce));
#if defined(BPR_INSTALLED_GIT_PROCESS_FAULT_INJECTION)
					const auto      isolation = aPath.parent_path().parent_path().parent_path();
					std::error_code injectionMarkerError;
					const auto      injectDestination = attempt == 0U
						&& std::filesystem::exists(
													   isolation
														   / "inject-probe-quarantine-destination",
													   injectionMarkerError)
						&& !injectionMarkerError;
					if (injectDestination) {
						quarantine = aPath.parent_path()
							/ (aRecursive
								   ? ".bpr-cleanup-destination-repository"
								   : ".bpr-cleanup-destination-spool");
					}
#endif
					std::error_code presenceError;
					if (
						std::filesystem::exists(
							quarantine,
							presenceError)
						|| presenceError) {
						continue;
					}
#if defined(BPR_INSTALLED_GIT_PROCESS_FAULT_INJECTION)
					if (injectDestination) {
						const auto injected = aRecursive
							? make_private_directory(quarantine)
								&& write_private_file(
									quarantine / "destination-canary",
									"quarantine-repository-canary")
							: write_private_file(
								  quarantine,
								  "quarantine-spool-canary");
						if (!injected) {
							return false;
						}
					}
#endif
					std::error_code renameError;
					if (!rename_no_replace(aPath, quarantine, renameError)) {
						std::error_code destinationError;
						if (
							std::filesystem::exists(
								quarantine,
								destinationError)
							&& !destinationError) {
							continue;
						}
						return false;
					}
					const auto quarantined = exact_identity(quarantine, aExpected.Kind);
					if (quarantined != aExpected) {
						std::error_code originalError;
						const auto      originalPresent = std::filesystem::exists(aPath, originalError);
						if (!originalError && !originalPresent) {
							std::error_code restoreError;
							static_cast<void>(rename_no_replace(
								quarantine,
								aPath,
								restoreError));
						}
						return false;
					}
					aPath = std::move(quarantine);

					std::error_code removeError;
					if (aRecursive) {
						static_cast<void>(
							std::filesystem::remove_all(aPath, removeError));
					} else {
						static_cast<void>(
							std::filesystem::remove(aPath, removeError));
					}
					std::error_code removalPresenceError;
					const auto      present = std::filesystem::exists(
						aPath,
						removalPresenceError);
					return !removeError && !removalPresenceError && !present;
				}
				return false;
			} catch (...) {
				return false;
			}
		}

#if defined(Q_OS_UNIX) || defined(Q_OS_WIN)
	#if defined(Q_OS_WIN)
		namespace win_guard                         = adapters::agent::detail;
		using journal_native                        = HANDLE;
		inline const journal_native journal_invalid = INVALID_HANDLE_VALUE;
	#else
		using journal_native                            = int;
		inline constexpr journal_native journal_invalid = -1;
	#endif
		void close_journal(const journal_native aValue) noexcept
		{
			if (aValue != journal_invalid) {
	#if defined(Q_OS_WIN)
				static_cast<void>(CloseHandle(aValue));
	#else
				static_cast<void>(::close(aValue));
	#endif
			}
		}
		class workspace_descriptor
		{
		public:
			explicit workspace_descriptor(journal_native aValue)
				: Value{ aValue }
			{ }
			~workspace_descriptor() { close_journal(Value); }
			workspace_descriptor(const workspace_descriptor&)                                  = delete;
			auto               operator=(const workspace_descriptor&) -> workspace_descriptor& = delete;
			[[nodiscard]] auto get() const noexcept -> journal_native { return Value; }
			[[nodiscard]] auto valid() const noexcept -> bool { return Value != journal_invalid; }
			[[nodiscard]] auto release() noexcept -> journal_native { return std::exchange(Value, journal_invalid); }

		private:
			journal_native Value;
		};
		void workspace_checkpoint([[maybe_unused]] std::string_view aName)
		{
	#if defined(BPR_WORKSPACE_OWNERSHIP_FAULT_INJECTION)
			installed_workspace_checkpoint(aName);
	#endif
		}
		[[nodiscard]] auto absent(const std::filesystem::path& aPath) -> bool
		{
			std::error_code error;
			const auto      status = std::filesystem::symlink_status(aPath, error);
			return error == std::errc::no_such_file_or_directory || (!error && status.type() == std::filesystem::file_type::not_found);
		}
		using ownership_identity                              = std::array<std::uint64_t, 4U>;
		constexpr std::size_t maximum_workspace_records       = 64U;
		constexpr std::size_t maximum_workspace_journal_bytes = 64U * 1024U;
		// [[BPR-2125]]. Deliberately not JSON. Durable before any migration
		// body write; removed only after the complete replacement is durable.
		constexpr char workspace_migration_marker = '!';
		// RFC-BPR-0096, owner continue-at-latest amendment. Frames the copy a
		// compaction leaves after the old lines (`journal_compact`), and stands
		// first while the lines are rewritten. Never part of a record line.
		constexpr char workspace_compaction_marker = '%';
		// The old lines, the copy and its two marks: a record compacted at its
		// bound still fits while the compaction runs.
		constexpr std::size_t maximum_compacting_journal_bytes = 2U * maximum_workspace_journal_bytes + 2U;
		// A move compacts the record once its next line would pass half the
		// bound, so the lines a cleanup appends always fit after it.
		constexpr std::size_t workspace_journal_compaction_bytes = maximum_workspace_journal_bytes / 2U;

	#if defined(Q_OS_WIN)
		// [[BPR-0622]]. The Windows journal primitives. Privacy is the exact
		// protected current-user descriptor the journal and its directories are
		// created with, read back from the opened handle; the weaker path-level
		// private_directory check alone does not prove it. Locks are the fixed
		// guard range the launcher and supervisor share.
		[[nodiscard]] auto windows_object_private(const std::filesystem::path& aPath, const bool aDirectory) -> bool
		{
			const auto principals = win_guard::windows_private_principals::load();
			if (!principals) {
				return false;
			}
			const auto handle = win_guard::windows_handle{ CreateFileW(
				aPath.c_str(), READ_CONTROL | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr) };
			return static_cast<bool>(handle) && win_guard::windows_private_to_current_user(handle.get(), *principals, aDirectory);
		}
		[[nodiscard]] auto journal_lock(const journal_native aHandle, const bool aExclusive) -> bool
		{
			auto overlapped       = OVERLAPPED{ };
			overlapped.Offset     = static_cast<DWORD>(win_guard::windows_workspace_guard_lock_offset & 0xFFFF'FFFFULL);
			overlapped.OffsetHigh = static_cast<DWORD>(win_guard::windows_workspace_guard_lock_offset >> 32U);
			return LockFileEx(aHandle, LOCKFILE_FAIL_IMMEDIATELY | (aExclusive ? LOCKFILE_EXCLUSIVE_LOCK : 0U), 0U, 1U, 0U, &overlapped) != FALSE;
		}
		[[nodiscard]] auto journal_unlock(const journal_native aHandle) -> bool
		{
			auto overlapped       = OVERLAPPED{ };
			overlapped.Offset     = static_cast<DWORD>(win_guard::windows_workspace_guard_lock_offset & 0xFFFF'FFFFULL);
			overlapped.OffsetHigh = static_cast<DWORD>(win_guard::windows_workspace_guard_lock_offset >> 32U);
			return UnlockFileEx(aHandle, 0U, 1U, 0U, &overlapped) != FALSE;
		}
		[[nodiscard]] auto lock_busy() -> bool
		{
			return GetLastError() == ERROR_LOCK_VIOLATION;
		}
	#else
		[[nodiscard]] auto journal_lock(const journal_native aDescriptor, const bool aExclusive) -> bool
		{
			return ::flock(aDescriptor, (aExclusive ? LOCK_EX : LOCK_SH) | LOCK_NB) == 0;
		}
		[[nodiscard]] auto lock_busy() -> bool
		{
			return errno == EWOULDBLOCK || errno == EAGAIN;
		}
	#endif

		/// The owner holds a shared lock; cleanup needs exclusive access. flock
		/// converts in place and can drop the shared lock on failure; Windows
		/// releases and retakes. Either way the registry boundary lock the caller
		/// holds excludes recovery until shared ownership is restored.
		[[nodiscard]] auto upgrade_journal_lock(const journal_native aHandle, bool& aPoisoned) -> bool
		{
	#if defined(Q_OS_WIN)
			if (!journal_unlock(aHandle)) {
				aPoisoned = true;
				return false;
			}
	#endif
			if (journal_lock(aHandle, true)) {
				return true;
			}
			if (!journal_lock(aHandle, false)) {
				aPoisoned = true;
			}
			return false;
		}
		/// Back to the shared lock an owner holds while its workspace lives,
		/// after a move held it exclusively.
		[[nodiscard]] auto downgrade_journal_lock(const journal_native aHandle, bool& aPoisoned) -> bool
		{
	#if defined(Q_OS_WIN)
			if (!journal_unlock(aHandle)) {
				aPoisoned = true;
				return false;
			}
	#endif
			if (!journal_lock(aHandle, false)) {
				aPoisoned = true;
				return false;
			}
			return true;
		}

		[[nodiscard]] auto workspace_private_directory(const std::filesystem::path& aPath) -> bool
		{
	#if defined(Q_OS_WIN)
			return private_directory(aPath) && windows_object_private(aPath, true);
	#else
			return private_directory(aPath);
	#endif
		}
		[[nodiscard]] auto workspace_empty_private_directory(const std::filesystem::path& aPath) -> bool
		{
			std::error_code error;
			return workspace_private_directory(aPath) && std::filesystem::is_empty(aPath, error) && !error;
		}
		[[nodiscard]] auto workspace_private_file(const std::filesystem::path& aPath) -> bool
		{
	#if defined(Q_OS_WIN)
			return private_regular_file(aPath) && windows_object_private(aPath, false);
	#else
			return private_regular_file(aPath);
	#endif
		}

		/// [[BPR-1870]]. Narrows one of the application's own workspace objects
		/// (the neighbourhood, the registry or a record) that
		/// exists wider than private. Only an object this user owns, opened
		/// without following a link and shown to be the named one, that is a
		/// real folder or a single-link regular file, is changed, and only
		/// through that opened handle: POSIX `fchmod` to `0700` or `0600`,
		/// Windows the exact owner-private descriptor. Nothing above these
		/// objects is ever changed. The caller re-reads the object afterwards.
		[[nodiscard]] auto tighten_workspace_object(const std::filesystem::path& aPath, const bool aDirectory) -> bool
		{
			if (canonical_existing(aPath) != aPath) {
				return false;
			}
	#if defined(Q_OS_WIN)
			const auto principals = win_guard::windows_private_principals::load();
			if (!principals) {
				return false;
			}
			const auto handle      = workspace_descriptor{ CreateFileW(
				aPath.c_str(), READ_CONTROL | WRITE_DAC | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
				OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr) };
			auto       tag         = FILE_ATTRIBUTE_TAG_INFO{ };
			auto       information = BY_HANDLE_FILE_INFORMATION{ };
			if (!handle.valid() || GetFileInformationByHandleEx(handle.get(), FileAttributeTagInfo, &tag, sizeof(tag)) == FALSE
				|| (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U
				|| ((tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U) != aDirectory
				|| GetFileInformationByHandle(handle.get(), &information) == FALSE
				|| (!aDirectory && information.nNumberOfLinks != 1U)) {
				return false;
			}
			PSID                 owner      = nullptr;
			PSECURITY_DESCRIPTOR descriptor = nullptr;
			if (GetSecurityInfo(handle.get(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, nullptr, nullptr, nullptr, &descriptor) != ERROR_SUCCESS) {
				return false;
			}
			const auto freed = std::unique_ptr<void, decltype(&LocalFree)>{ descriptor, &LocalFree };
			if (owner == nullptr || EqualSid(owner, principals->user()) == FALSE) {
				return false;
			}
			auto exact = win_guard::windows_private_descriptor::make(*principals, aDirectory);
			return exact
				&& SetSecurityInfo(handle.get(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr, exact->acl(), nullptr)
				== ERROR_SUCCESS
				&& win_guard::windows_private_to_current_user(handle.get(), *principals, aDirectory);
	#else
			const auto  handle = workspace_descriptor{ ::open(aPath.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK | (aDirectory ? O_DIRECTORY : 0)) };
			struct stat held{ };
			struct stat named{ };
			if (!handle.valid() || ::fstat(handle.get(), &held) != 0 || ::lstat(aPath.c_str(), &named) != 0
				|| held.st_dev != named.st_dev || held.st_ino != named.st_ino || held.st_uid != ::geteuid()
				|| (aDirectory ? !S_ISDIR(held.st_mode) : (!S_ISREG(held.st_mode) || held.st_nlink != 1))) {
				return false;
			}
			return ::fchmod(handle.get(), aDirectory ? S_IRWXU : static_cast<mode_t>(S_IRUSR | S_IWUSR)) == 0;
	#endif
		}
		/// [[BPR-1870]]. True when the object is private, or was narrowed by
		/// `tighten_workspace_object` and now reads back private; the check is
		/// then recorded as repaired.
		[[nodiscard]] auto admit_workspace_object(const std::filesystem::path& aPath, const bool aDirectory, const workspace_refusal_check aCheck,
												  workspace_recovery_refusal* aRefusal) -> bool
		{
			const auto admitted = [&] { return aDirectory ? workspace_private_directory(aPath) : workspace_private_file(aPath); };
			if (admitted()) {
				return true;
			}
			if (!tighten_workspace_object(aPath, aDirectory) || !admitted()) {
				return false;
			}
			if (aRefusal != nullptr) {
				aRefusal->Repaired.push_back(aCheck);
			}
			return true;
		}

		/// Exclusive creation of one private directory; never adopts an existing one.
		[[nodiscard]] auto create_workspace_directory(const std::filesystem::path& aPath) -> bool
		{
	#if defined(Q_OS_WIN)
			const auto principals = win_guard::windows_private_principals::load();
			auto       descriptor = principals ? win_guard::windows_private_descriptor::make(*principals, true) : std::nullopt;
			return descriptor && CreateDirectoryW(aPath.c_str(), descriptor->attributes()) != FALSE;
	#else
			return ::mkdir(aPath.c_str(), S_IRWXU) == 0;
	#endif
		}

		[[nodiscard]] auto sync_workspace_directory(const std::filesystem::path& aPath) -> bool
		{
	#if defined(Q_OS_WIN)
			// NTFS flushes a directory's metadata through a handle opened for
			// writing with backup semantics.
			const auto handle = win_guard::windows_handle{ CreateFileW(
				aPath.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr) };
			return static_cast<bool>(handle) && FlushFileBuffers(handle.get()) != FALSE;
	#else
			const auto fd = ::open(aPath.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
			if (fd < 0) {
				return false;
			}
			const auto result = ::fsync(fd) == 0;
			static_cast<void>(::close(fd));
			return result;
	#endif
		}

		struct journal_status
		{
			ownership_identity File{ };
			std::uint64_t      Size    = 0U;
			bool               Private = false;
			/// [[BPR-2118]]. The live mount number, for the Version 1 upgrade
			/// rule only; on macOS the stored identity never carries it.
			std::uint64_t Device = 0U;
		};
		/// Exact identity, size and privacy of an open journal: a single-link
		/// regular file owned privately by the current user.
		[[nodiscard]] auto journal_stat(const journal_native aHandle) -> std::optional<journal_status>
		{
	#if defined(Q_OS_WIN)
			const auto identity   = win_guard::windows_regular_file_identity(aHandle);
			const auto principals = win_guard::windows_private_principals::load();
			auto       size       = LARGE_INTEGER{ };
			if (!identity || !principals || GetFileSizeEx(aHandle, &size) == FALSE || size.QuadPart < 0) {
				return std::nullopt;
			}
			return journal_status{
				.File    = *identity,
				.Size    = static_cast<std::uint64_t>(size.QuadPart),
				.Private = win_guard::windows_private_to_current_user(aHandle, *principals, false),
				.Device  = (*identity)[1],
			};
	#else
			struct stat info{ };
			if (::fstat(aHandle, &info) != 0 || !S_ISREG(info.st_mode) || info.st_nlink != 1 || info.st_size < 0) {
				return std::nullopt;
			}
			// [[BPR-2118]]. Durable: the volume UUID on macOS, so a remount
			// does not orphan the record.
			const auto durable = bpr::platform::durable_volume_identity::of_descriptor(aHandle, 1U);
			if (!durable || (*durable)[3] != static_cast<std::uint64_t>(info.st_ino)) {
				return std::nullopt;
			}
			return journal_status{
				.File    = *durable,
				.Size    = static_cast<std::uint64_t>(info.st_size),
				.Private = info.st_uid == ::geteuid() && (info.st_mode & static_cast<mode_t>(S_IRWXG | S_IRWXO)) == 0,
				.Device  = static_cast<std::uint64_t>(info.st_dev),
			};
	#endif
		}
		[[nodiscard]] auto journal_read(const journal_native aHandle, std::string& aBytes) -> bool
		{
			std::size_t read = 0U;
			while (read < aBytes.size()) {
	#if defined(Q_OS_WIN)
				auto overlapped       = OVERLAPPED{ };
				overlapped.Offset     = static_cast<DWORD>(read & 0xFFFF'FFFFU);
				overlapped.OffsetHigh = static_cast<DWORD>(static_cast<std::uint64_t>(read) >> 32U);
				auto count            = DWORD{ 0U };
				if (ReadFile(aHandle, aBytes.data() + read, static_cast<DWORD>(aBytes.size() - read), &count, &overlapped) == FALSE || count == 0U) {
					return false;
				}
	#else
				const auto count = ::pread(aHandle, aBytes.data() + read, aBytes.size() - read, static_cast<off_t>(read));
				if (count < 0 && errno == EINTR) {
					continue;
				}
				if (count <= 0) {
					return false;
				}
	#endif
				read += static_cast<std::size_t>(count);
			}
			return true;
		}
		[[nodiscard]] auto journal_truncate(const journal_native aHandle, const std::uint64_t aSize) -> bool
		{
	#if defined(Q_OS_WIN)
			auto position     = LARGE_INTEGER{ };
			position.QuadPart = static_cast<LONGLONG>(aSize);
			return SetFilePointerEx(aHandle, position, nullptr, FILE_BEGIN) != FALSE && SetEndOfFile(aHandle) != FALSE
				&& FlushFileBuffers(aHandle) != FALSE;
	#else
			return ::ftruncate(aHandle, static_cast<off_t>(aSize)) == 0 && ::fsync(aHandle) == 0;
	#endif
		}
		/// [[BPR-2125]]. Keep the same inode but never expose a replacement
		/// prefix as cleanup authority. The invalid first byte is durable
		/// before the body is touched, and stays invalid through its truncate
		/// and flush. Publishing the opening JSON byte is the last write.
		[[nodiscard]] auto journal_rewrite(const journal_native aHandle, const std::string_view aBytes) -> bool
		{
			if (aBytes.empty() || aBytes.front() != '{' || aBytes.size() > maximum_workspace_journal_bytes) {
				return false;
			}
			const auto admitted = [](const std::string_view aOperation, const std::size_t aRequested) -> std::optional<std::size_t> {
	#if defined(BPR_WORKSPACE_OWNERSHIP_FAULT_INJECTION)
				return installed_workspace_migration_io(aOperation, aRequested);
	#else
				static_cast<void>(aOperation);
				return aRequested;
	#endif
			};
			const auto write = [&](const std::string_view aOperation, const std::size_t aStart, const std::string_view aPart) {
				std::size_t written = 0U;
				while (written < aPart.size()) {
					const auto allowed = admitted(aOperation, aPart.size() - written);
					if (!allowed || *allowed == 0U || *allowed > aPart.size() - written) {
						return false;
					}
					const auto offset = aStart + written;
	#if defined(Q_OS_WIN)
					auto overlapped       = OVERLAPPED{ };
					overlapped.Offset     = static_cast<DWORD>(offset & 0xFFFF'FFFFU);
					overlapped.OffsetHigh = static_cast<DWORD>(static_cast<std::uint64_t>(offset) >> 32U);
					auto count            = DWORD{ 0U };
					if (WriteFile(aHandle, aPart.data() + written, static_cast<DWORD>(*allowed), &count, &overlapped) == FALSE || count == 0U) {
						return false;
					}
	#else
					const auto count = ::pwrite(aHandle, aPart.data() + written, *allowed, static_cast<off_t>(offset));
					if (count < 0 && errno == EINTR) {
						continue;
					}
					if (count <= 0) {
						return false;
					}
	#endif
					written += static_cast<std::size_t>(count);
				}
				return true;
			};
			const auto flush = [&](const std::string_view aOperation) {
				if (!admitted(aOperation, 0U)) {
					return false;
				}
	#if defined(Q_OS_WIN)
				return FlushFileBuffers(aHandle) != FALSE;
	#else
				return ::fsync(aHandle) == 0;
	#endif
			};
			workspace_checkpoint("migration-before-marker-write");
			if (!write("marker-write", 0U, std::string_view{ &workspace_migration_marker, 1U })) {
				return false;
			}
			workspace_checkpoint("migration-after-marker-write");
			if (!flush("marker-flush")) {
				return false;
			}
			workspace_checkpoint("migration-after-marker-flush");
			if (!write("body-write", 1U, aBytes.substr(1U))) {
				return false;
			}
			workspace_checkpoint("migration-after-body-write");
			if (!admitted("truncate", 0U)) {
				return false;
			}
	#if defined(Q_OS_WIN)
			auto position     = LARGE_INTEGER{ };
			position.QuadPart = static_cast<LONGLONG>(aBytes.size());
			if (SetFilePointerEx(aHandle, position, nullptr, FILE_BEGIN) == FALSE || SetEndOfFile(aHandle) == FALSE) {
				return false;
			}
	#else
			if (::ftruncate(aHandle, static_cast<off_t>(aBytes.size())) != 0) {
				return false;
			}
	#endif
			workspace_checkpoint("migration-after-truncate");
			if (!flush("body-flush")) {
				return false;
			}
			workspace_checkpoint("migration-after-body-flush");
			if (!write("commit-write", 0U, aBytes.substr(0U, 1U))) {
				return false;
			}
			workspace_checkpoint("migration-after-commit-write");
			if (!flush("commit-flush")) {
				return false;
			}
			workspace_checkpoint("migration-after-commit-flush");
			return true;
		}
		/// Appends within the journal bound and makes it durable. A partial or
		/// unflushed write poisons the owner.
		[[nodiscard]] auto journal_append(const journal_native aHandle, const std::string_view aBytes, bool& aPoisoned) -> bool
		{
	#if defined(Q_OS_WIN)
			auto end = LARGE_INTEGER{ };
			if (SetFilePointerEx(aHandle, LARGE_INTEGER{ }, &end, FILE_END) == FALSE || end.QuadPart < 0
				|| static_cast<std::uint64_t>(end.QuadPart) + aBytes.size() > maximum_workspace_journal_bytes) {
				return false;
			}
			std::size_t written = 0U;
			while (written < aBytes.size()) {
				auto count = DWORD{ 0U };
				if (WriteFile(aHandle, aBytes.data() + written, static_cast<DWORD>(aBytes.size() - written), &count, nullptr) == FALSE || count == 0U) {
					aPoisoned = true;
					return false;
				}
				written += count;
			}
			if (FlushFileBuffers(aHandle) == FALSE) {
				aPoisoned = true;
				return false;
			}
			return true;
	#else
			const auto offset = ::lseek(aHandle, 0, SEEK_END);
			if (offset < 0 || static_cast<std::uint64_t>(offset) + aBytes.size() > maximum_workspace_journal_bytes) {
				return false;
			}
			std::size_t written = 0U;
			while (written < aBytes.size()) {
				const auto count = ::write(aHandle, aBytes.data() + written, aBytes.size() - written);
				if (count < 0 && errno == EINTR) {
					continue;
				}
				if (count <= 0) {
					aPoisoned = true;
					return false;
				}
				written += static_cast<std::size_t>(count);
			}
			if (::fsync(aHandle) != 0) {
				aPoisoned = true;
				return false;
			}
			return true;
	#endif
		}
		/// Writes \p aBytes at \p aOffset, whole.
		[[nodiscard]] auto journal_write_at(const journal_native aHandle, const std::uint64_t aOffset, const std::string_view aBytes) -> bool
		{
			std::size_t written = 0U;
			while (written < aBytes.size()) {
				const auto offset = aOffset + written;
	#if defined(Q_OS_WIN)
				auto overlapped       = OVERLAPPED{ };
				overlapped.Offset     = static_cast<DWORD>(offset & 0xFFFF'FFFFU);
				overlapped.OffsetHigh = static_cast<DWORD>(offset >> 32U);
				auto count            = DWORD{ 0U };
				if (WriteFile(aHandle, aBytes.data() + written, static_cast<DWORD>(aBytes.size() - written), &count, &overlapped) == FALSE || count == 0U) {
					return false;
				}
	#else
				const auto count = ::pwrite(aHandle, aBytes.data() + written, aBytes.size() - written, static_cast<off_t>(offset));
				if (count < 0 && errno == EINTR) {
					continue;
				}
				if (count <= 0) {
					return false;
				}
	#endif
				written += static_cast<std::size_t>(count);
			}
			return true;
		}
		[[nodiscard]] auto journal_flush(const journal_native aHandle) -> bool
		{
	#if defined(Q_OS_WIN)
			return FlushFileBuffers(aHandle) != FALSE;
	#else
			return ::fsync(aHandle) == 0;
	#endif
		}
		/// Steps 3 to 5 of `journal_compact`, which a recovery repeats.
		[[nodiscard]] auto journal_finish_compaction(const journal_native aHandle, const std::string_view aBytes) -> bool
		{
			if (!journal_write_at(aHandle, 1U, aBytes.substr(1U)) || !journal_flush(aHandle)) {
				return false;
			}
			workspace_checkpoint("compact-after-body");
			if (!journal_write_at(aHandle, 0U, aBytes.substr(0U, 1U)) || !journal_flush(aHandle)) {
				return false;
			}
			workspace_checkpoint("compact-after-lead");
			return journal_truncate(aHandle, aBytes.size());
		}
		/// \brief RFC-BPR-0096, owner continue-at-latest amendment. A record's
		/// lines rewritten shorter, in place, so a crash at any write leaves a
		/// file `resolve_journal_compaction` reads as the old lines or the new.
		///
		/// \details The record's file keeps its identity (a conversation stores
		/// it, and a turn locks it), so the lines cannot be replaced by a
		/// rename. Each step is durable before the next:
		/// 1. The copy, `%<compacted>%`, after the old lines. A record line is
		///    JSON of numbers and hexadecimal text and never holds `%`.
		/// 2. `%` over the first byte: from here the copy decides.
		/// 3. The compacted lines after that first byte.
		/// 4. `{`, their own first byte: the compacted lines lead the file.
		/// 5. The rest is cut off.
		[[nodiscard]] auto journal_compact(const journal_native aHandle, const std::uint64_t aSize, const std::string_view aBytes) -> bool
		{
			if (aBytes.empty() || aBytes.front() != '{' || aBytes.size() >= aSize || aBytes.find(workspace_compaction_marker) != std::string_view::npos
				|| aSize + aBytes.size() + 2U > maximum_compacting_journal_bytes) {
				return false;
			}
			auto copy = std::string{ workspace_compaction_marker };
			copy += aBytes;
			copy += workspace_compaction_marker;
			if (!journal_write_at(aHandle, aSize, copy) || !journal_flush(aHandle)) {
				return false;
			}
			workspace_checkpoint("compact-after-copy");
			if (!journal_write_at(aHandle, 0U, std::string_view{ &workspace_compaction_marker, 1U }) || !journal_flush(aHandle)) {
				return false;
			}
			workspace_checkpoint("compact-after-mark");
			return journal_finish_compaction(aHandle, aBytes);
		}
		/// Opens an existing journal for the owner or recovery without following
		/// a link. Windows shares read and write with the launcher and supervisor
		/// guard opens, and delete so a completed journal can be removed.
		[[nodiscard]] auto open_journal(const std::filesystem::path& aPath) -> journal_native
		{
	#if defined(Q_OS_WIN)
			return CreateFileW(
				aPath.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
	#else
			return ::open(aPath.c_str(), O_RDWR | O_CLOEXEC | O_NOFOLLOW);
	#endif
		}
		enum class journal_creation : std::uint8_t {
			created,
			exists,
			failed,
		};
		[[nodiscard]] auto create_journal(const std::filesystem::path& aPath, journal_native& aHandle) -> journal_creation
		{
	#if defined(Q_OS_WIN)
			const auto principals = win_guard::windows_private_principals::load();
			auto       descriptor = principals ? win_guard::windows_private_descriptor::make(*principals, false) : std::nullopt;
			if (!descriptor) {
				return journal_creation::failed;
			}
			aHandle = CreateFileW(
				aPath.c_str(), GENERIC_READ | GENERIC_WRITE | DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, descriptor->attributes(),
				CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
			if (aHandle == INVALID_HANDLE_VALUE) {
				return GetLastError() == ERROR_FILE_EXISTS ? journal_creation::exists : journal_creation::failed;
			}
			return journal_creation::created;
	#else
			aHandle = ::open(aPath.c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, S_IRUSR | S_IWUSR);
			if (aHandle < 0) {
				return errno == EEXIST ? journal_creation::exists : journal_creation::failed;
			}
			return journal_creation::created;
	#endif
		}
		/// Removes the completed journal while its lock is still held. Windows
		/// uses POSIX delete semantics, so the name disappears at once.
		[[nodiscard]] auto delete_journal(const journal_native aHandle, const std::filesystem::path& aPath) -> bool
		{
	#if defined(Q_OS_WIN)
			static_cast<void>(aPath);
			auto disposition  = FILE_DISPOSITION_INFO_EX{ };
			disposition.Flags = FILE_DISPOSITION_FLAG_DELETE | FILE_DISPOSITION_FLAG_POSIX_SEMANTICS;
			return SetFileInformationByHandle(aHandle, FileDispositionInfoEx, &disposition, sizeof(disposition)) != FALSE;
	#else
			static_cast<void>(aHandle);
			return ::unlink(aPath.c_str()) == 0;
	#endif
		}
	#if defined(Q_OS_WIN)
		/// [[BPR-1857]]. `DOMAIN\name` for \p aSid, else its `S-1-…` form, so
		/// a refusal can say whose access it found. Only a refusal asks.
		[[nodiscard]] auto windows_account_text(const PSID aSid) -> std::string
		{
			if (aSid == nullptr) {
				return { };
			}
			std::array<wchar_t, 256U> name{ };
			std::array<wchar_t, 256U> domain{ };
			auto                      nameSize   = static_cast<DWORD>(name.size());
			auto                      domainSize = static_cast<DWORD>(domain.size());
			auto                      use        = SID_NAME_USE{ };
			auto                      text       = std::wstring{ };
			if (LookupAccountSidW(nullptr, aSid, name.data(), &nameSize, domain.data(), &domainSize, &use) != FALSE) {
				text = domainSize > 0U ? std::wstring{ domain.data() } + L"\\" + name.data() : std::wstring{ name.data() };
			} else if (LPWSTR sid = nullptr; ConvertSidToStringSidW(aSid, &sid) != FALSE) {
				text = sid;
				static_cast<void>(LocalFree(sid));
			}
			const auto bytes = std::filesystem::path{ text }.u8string();
			return { reinterpret_cast<const char*>(bytes.data()), bytes.size() };
		}
	#endif
		/// The neighbourhood's parent may not be writable by anyone but this user
		/// (and, on Windows, the package, SYSTEM and Administrators, the analogue of
		/// root), so nobody else can swap the neighbourhood out from under it.
		/// [[BPR-1857]]. \p aAccount, when given, receives the owner or the
		/// account whose write access refused it.
		[[nodiscard]] auto workspace_parent_trusted(const std::filesystem::path& aParent, std::string* aAccount = nullptr) -> bool
		{
	#if defined(Q_OS_WIN)
			if (canonical_existing(aParent) != aParent || !private_directory(aParent)) {
				return false;
			}
			const auto           principals = win_guard::windows_private_principals::load();
			const auto           handle     = win_guard::windows_handle{ CreateFileW(
				aParent.c_str(), READ_CONTROL | FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
				FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr) };
			PSID                 owner      = nullptr;
			PACL                 dacl       = nullptr;
			PSECURITY_DESCRIPTOR descriptor = nullptr;
			if (!principals || !handle
				|| GetSecurityInfo(handle.get(), SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION, &owner, nullptr, &dacl, nullptr, &descriptor)
					!= ERROR_SUCCESS) {
				return false;
			}
			const auto freed = std::unique_ptr<void, decltype(&LocalFree)>{ descriptor, &LocalFree };
			if (owner == nullptr || EqualSid(owner, principals->user()) == FALSE || dacl == nullptr) {
				if (aAccount != nullptr && owner != nullptr) {
					*aAccount = "owner " + windows_account_text(owner);
				}
				return false;
			}
			// OWNER RIGHTS grants only to the object's owner, which is this user;
			// CPython's private mkdir writes exactly SYSTEM, Administrators and it.
			std::array<BYTE, SECURITY_MAX_SID_SIZE> system{ };
			std::array<BYTE, SECURITY_MAX_SID_SIZE> administrators{ };
			std::array<BYTE, SECURITY_MAX_SID_SIZE> ownerRights{ };
			auto                                    systemSize         = static_cast<DWORD>(system.size());
			auto                                    administratorsSize = static_cast<DWORD>(administrators.size());
			auto                                    ownerRightsSize    = static_cast<DWORD>(ownerRights.size());
			if (CreateWellKnownSid(WinLocalSystemSid, nullptr, system.data(), &systemSize) == FALSE
				|| CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, administrators.data(), &administratorsSize) == FALSE
				|| CreateWellKnownSid(WinCreatorOwnerRightsSid, nullptr, ownerRights.data(), &ownerRightsSize) == FALSE) {
				return false;
			}
			constexpr auto write_rights = static_cast<ACCESS_MASK>(
				FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_EA | FILE_WRITE_ATTRIBUTES | FILE_DELETE_CHILD | DELETE | WRITE_DAC | WRITE_OWNER
				| GENERIC_WRITE | GENERIC_ALL);
			for (DWORD index = 0U; index < dacl->AceCount; ++index) {
				void* entry = nullptr;
				if (GetAce(dacl, index, &entry) == FALSE) {
					return false;
				}
				const auto* const header = static_cast<ACE_HEADER*>(entry);
				// [[BPR-1857]]. An inherit-only entry grants nothing on this
				// folder: it only seeds what is created inside it, and the
				// neighbourhood is created with a protected descriptor that
				// inherits nothing. Corporate profiles commonly carry one, for
				// CREATOR OWNER or an administrators' group, and refusing it was
				// a false refusal.
				if ((header->AceFlags & INHERIT_ONLY_ACE) != 0U) {
					continue;
				}
				// [[BPR-0825]]. A deny entry can only narrow access. Every other type
				// that is not a plain allow (object, callback, compound or unknown)
				// may grant write to a principal this walk cannot identify, so the
				// parent is refused rather than trusted past it.
				if (header->AceType == ACCESS_DENIED_ACE_TYPE || header->AceType == ACCESS_DENIED_OBJECT_ACE_TYPE
					|| header->AceType == ACCESS_DENIED_CALLBACK_ACE_TYPE || header->AceType == ACCESS_DENIED_CALLBACK_OBJECT_ACE_TYPE) {
					continue;
				}
				if (header->AceType != ACCESS_ALLOWED_ACE_TYPE) {
					return false;
				}
				const auto* const allowed = static_cast<ACCESS_ALLOWED_ACE*>(entry);
				const auto        sid     = static_cast<PSID>(static_cast<void*>(const_cast<DWORD*>(&allowed->SidStart)));
				if ((allowed->Mask & write_rights) == 0U || EqualSid(sid, principals->user()) != FALSE
					|| (principals->container() != nullptr && EqualSid(sid, principals->container()) != FALSE)
					|| EqualSid(sid, system.data()) != FALSE || EqualSid(sid, administrators.data()) != FALSE
					|| EqualSid(sid, ownerRights.data()) != FALSE) {
					continue;
				}
				if (aAccount != nullptr) {
					*aAccount = windows_account_text(sid);
				}
				return false;
			}
			return true;
	#else
			static_cast<void>(aAccount);
			struct stat info{ };
			return canonical_existing(aParent) == aParent && ::lstat(aParent.c_str(), &info) == 0 && S_ISDIR(info.st_mode)
				&& info.st_uid == ::geteuid() && (info.st_mode & static_cast<mode_t>(S_IWGRP | S_IWOTH)) == 0;
	#endif
		}
		/// The registry and neighbourhood roots themselves: created private, or an
		/// existing one accepted only when it is private.
		[[nodiscard]] auto make_workspace_root_directory(const std::filesystem::path& aPath) -> bool
		{
	#if defined(Q_OS_WIN)
			if (!absent(aPath)) {
				return workspace_private_directory(aPath);
			}
			if (!create_workspace_directory(aPath) && GetLastError() != ERROR_ALREADY_EXISTS) {
				return false;
			}
			return workspace_private_directory(aPath);
	#else
			return make_private_directory(aPath);
	#endif
		}
		/// [[BPR-2118]]. Version 2 lines store durable identities
		/// (`ownership_id`); Version 1 lines stored the mount's `st_dev` on
		/// macOS and are read once and rewritten.
		constexpr std::uint32_t workspace_record_version = 2U;
		struct workspace_record
		{
			std::uint32_t Version = workspace_record_version;
			// 0 reserved, 1 parent owned, 2 materializing, 3 ready,
			// 4 child cleanup planned, 5 parent cleanup planned, 6 removed,
			// 7 retained by a durable conversation.
			std::uint32_t                                 Phase = 0U;
			std::string                                   Token;
			ownership_identity                            Registry{ };
			ownership_identity                            Neighbourhood{ };
			ownership_identity                            File{ };
			ownership_identity                            Parent{ };
			ownership_identity                            Child{ };
			std::array<std::uint64_t, 10U>                Scope{ };
			std::array<std::array<std::uint8_t, 32U>, 3U> AuthorityFingerprints{ };
			std::string                                   Head;
			/// The head a retained workspace moved from (RFC-BPR-0096, owner
			/// continue-at-latest amendment, 2026-11-24). Absent until the
			/// first move, and then not written, so an unmoved record reads as
			/// before. A journal that has one cannot be read by an older
			/// version, which refuses unknown keys.
			std::optional<std::string> PreviousHead;
			auto                       operator<=>(const workspace_record&) const = default;
			struct glaze
			{
				using self                  = workspace_record;
				static constexpr auto value = glz::object(
					"Version", &self::Version, "Phase", &self::Phase, "Token", &self::Token,
					"Registry", &self::Registry, "Neighbourhood", &self::Neighbourhood,
					"File", &self::File, "Parent", &self::Parent, "Child", &self::Child,
					"Scope", &self::Scope, "AuthorityFingerprints", &self::AuthorityFingerprints, "Head", &self::Head,
					"PreviousHead", &self::PreviousHead);
			};
		};

		/// [[BPR-2118]]. The identity the ownership journal stores and a
		/// retained conversation keeps: the exact identity of \p aPath, with
		/// the volume's APFS UUID in place of the mount's `st_dev` on macOS.
		/// Elsewhere it is the exact identity unchanged. All zero when the
		/// path is not this user's folder or single-link file of that kind.
		[[nodiscard]] auto ownership_id(const std::filesystem::path& aPath, exact_artifact_kind aKind) -> ownership_identity
		{
			const auto identity = exact_identity(aPath, aKind);
			if (!identity) {
				return { };
			}
	#if defined(Q_OS_MACOS)
			const auto directory  = aKind == exact_artifact_kind::directory;
			const auto descriptor = workspace_descriptor{ ::open(aPath.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK | (directory ? O_DIRECTORY : 0)) };
			if (!descriptor.valid() || exact_identity(descriptor.get(), aKind) != identity) {
				return { };
			}
			const auto durable = bpr::platform::durable_volume_identity::of_descriptor(descriptor.get(), workspace_directory_identity(*identity).Opaque[0]);
			if (!durable || (*durable)[3] != identity->ObjectLow || exact_identity(aPath, aKind) != identity) {
				return { };
			}
			return *durable;
	#else
			return workspace_directory_identity(*identity).Opaque;
	#endif
		}
		/// [[BPR-2118]]. Kind and inode agree: the same object, perhaps named
		/// through another mount number.
		[[nodiscard]] constexpr auto same_object(const ownership_identity& aLeft, const ownership_identity& aRight) noexcept -> bool
		{
			return aLeft != ownership_identity{ } && aLeft[0] == aRight[0] && aLeft[3] == aRight[3];
		}
		/// [[BPR-2118]]. A retained conversation's stored identity names the
		/// one its journal records when they are equal, or, on macOS, when it
		/// is that object's Version 1 form: kind and inode equal, with the mount
		/// number it was made on where the volume UUID now stands. The caller
		/// has just checked the journal against the live paths, so the journal,
		/// not the stored copy, says which volume the object is on.
		[[nodiscard]] constexpr auto retained_identity_names(const ownership_identity& aStored, const ownership_identity& aRecorded) noexcept -> bool
		{
	#if defined(Q_OS_MACOS)
			return aStored == aRecorded || (same_object(aStored, aRecorded) && aStored[2] == 0U);
	#else
			return aStored == aRecorded;
	#endif
		}
		[[nodiscard]] auto record_transition(const workspace_record& aOld, const workspace_record& aNew) -> bool
		{
			const auto oldPhase = aOld.Phase;
			const auto phase    = aNew.Phase;
			if (!((phase == oldPhase + 1U && oldPhase < 6U)
				  || (oldPhase == 0U && phase == 6U) || (oldPhase == 1U && phase == 5U)
				  || (oldPhase == 2U && phase == 4U) || (oldPhase == 3U && phase == 7U) || (oldPhase == 7U && phase == 4U)
				  || (oldPhase == 7U && phase == 7U))) {
				return false;
			}
			auto adjusted  = aNew;
			adjusted.Phase = oldPhase;
			// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24: a
			// retained workspace moves to a new head, and the line says which
			// head it left. Nothing else changes.
			if (oldPhase == 7U && phase == 7U) {
				if (aNew.Head == aOld.Head || aNew.PreviousHead != aOld.Head) {
					return false;
				}
				adjusted.Head         = aOld.Head;
				adjusted.PreviousHead = aOld.PreviousHead;
			}
			if (oldPhase == 0U && phase == 1U) {
				if (!application::valid(application::agent_workspace_directory_identity{ aNew.Parent }) || aNew.Parent[0] != 2U) {
					return false;
				}
				adjusted.Parent = aOld.Parent;
			}
			if (oldPhase == 1U && phase == 2U) {
				if (!application::valid(application::agent_workspace_directory_identity{ aNew.Child }) || aNew.Child[0] != 2U) {
					return false;
				}
				adjusted.Child = aOld.Child;
			}
			return adjusted == aOld;
		}

		/// The `.git/bpr-owned-workspace` marker of \p aRecord's workspace at
		/// \p aHead.
		[[nodiscard]] auto workspace_marker(const workspace_record& aRecord, const std::string_view aHead) -> std::string
		{
			return "bpr-agent-workspace-v1:" + std::to_string(aRecord.Scope[0]) + ":" + std::to_string(aRecord.Scope[4]) + ":" + std::string{ aHead } + "\n";
		}
		/// The marker at \p aPath is the one of the record's head, or of the
		/// head it moved from: a move appends its line before it rewrites the
		/// marker (RFC-BPR-0096, owner continue-at-latest amendment,
		/// 2026-11-24).
		[[nodiscard]] auto workspace_marker_names(const std::filesystem::path& aPath, const workspace_record& aRecord) -> bool
		{
			return read_exact_file(aPath, workspace_marker(aRecord, aRecord.Head))
				|| (aRecord.PreviousHead && read_exact_file(aPath, workspace_marker(aRecord, *aRecord.PreviousHead)));
		}

		/// A conversation's stored marker names the record's head, or the head
		/// it moved from when the conversation was not yet told of the move.
		[[nodiscard]] auto stored_marker_named(const workspace_record& aRecord, const std::string_view aStored) -> bool
		{
			return aStored == workspace_marker(aRecord, aRecord.Head) || (aRecord.PreviousHead && aStored == workspace_marker(aRecord, *aRecord.PreviousHead));
		}

		class workspace_ownership final : public installed_agent_workspace_ownership
		{
		public:
			workspace_ownership(std::filesystem::path aRegistry, std::filesystem::path aNeighbourhood, workspace_record aRecord, journal_native aDescriptor)
				: Record{ std::move(aRecord) }
				, Registry{ std::move(aRegistry) }
				, Neighbourhood{ std::move(aNeighbourhood) }
				, Descriptor{ aDescriptor }
			{
				Journal                = Registry / (Record.Token + ".jsonl");
				Layout.Parent          = Neighbourhood / ("betterpullreview-agent-" + Record.Token);
				Layout.Workspace       = Layout.Parent / "workspace";
				Layout.Guard           = { .Path = path_text(Journal), .FileIdentity = Record.File };
				Layout.OwnershipMarker = workspace_marker(Record, Record.Head);
				refresh_identities();
			}
			~workspace_ownership() override
			{
				close_journal(Descriptor);
			}
			[[nodiscard]] auto layout() const noexcept -> const installed_agent_workspace_layout& override { return Layout; }
			[[nodiscard]] auto boundary_valid() const -> bool
			{
				return !Poisoned && workspace_private_directory(Registry) && workspace_private_directory(Neighbourhood)
					&& ownership_id(Registry, exact_artifact_kind::directory) == Record.Registry
					&& ownership_id(Neighbourhood, exact_artifact_kind::directory) == Record.Neighbourhood
					&& workspace_private_file(Journal) && ownership_id(Journal, exact_artifact_kind::regular_file) == Record.File;
			}
			[[nodiscard]] auto append(workspace_record aNext, bool aInitial = false) -> bool
			{
				if (!boundary_valid() || (!aInitial && !record_transition(Record, aNext))) {
					return false;
				}
				std::string bytes;
				if (glz::write_json(aNext, bytes)) {
					return false;
				}
				bytes += '\n';
				if (!journal_append(Descriptor, bytes, Poisoned)) {
					return false;
				}
				Record = std::move(aNext);
				refresh_identities();
				workspace_checkpoint("journal-" + std::to_string(Record.Phase));
				return true;
			}
			[[nodiscard]] auto advance(std::uint32_t aPhase) -> bool
			{
				auto next  = Record;
				next.Phase = aPhase;
				return append(std::move(next));
			}
			/// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24:
			/// the line of a retained workspace's move to \p aHead.
			[[nodiscard]] auto moved_record(const std::string& aHead) const -> workspace_record
			{
				auto next         = Record;
				next.PreviousHead = Record.Head;
				next.Head         = aHead;
				return next;
			}
			/// The record has room for that line within \p aBound.
			[[nodiscard]] auto move_fits(const std::string& aHead, const std::size_t aBound = maximum_workspace_journal_bytes) const -> bool
			{
				std::string bytes;
				const auto  status = journal_stat(Descriptor);
				return !glz::write_json(moved_record(aHead), bytes) && status && status->Size + bytes.size() + 1U <= aBound;
			}
			/// Rewrites the record as its compacted lines (`journal_compact`),
			/// under the exclusive lock a move holds. A failure part way leaves
			/// the owner unusable; the next exclusive load finishes or undoes it.
			[[nodiscard]] auto compact() -> bool;
			[[nodiscard]] auto append_move(const std::string& aHead) -> bool
			{
				if (Record.Phase != 7U || !append(moved_record(aHead))) {
					return false;
				}
				Layout.OwnershipMarker = workspace_marker(Record, Record.Head);
				return true;
			}
			/// A workspace this process made: its owner's shared lock becomes
			/// exclusive for the move, and shared again after.
			[[nodiscard]] auto exclusive() -> bool { return upgrade_journal_lock(Descriptor, Poisoned); }
			[[nodiscard]] auto shared() -> bool { return downgrade_journal_lock(Descriptor, Poisoned); }
			[[nodiscard]] auto mark_ready(const bool aRetained) -> bool override
			{
				auto boundary = process_boundary_lock{ Registry };
				return boundary.valid() && boundary_valid() && Record.Phase == 2U
					&& directories_match() && read_exact_file(Layout.Workspace / ".git" / "bpr-owned-workspace", Layout.OwnershipMarker) && advance(3U)
					&& (!aRetained || advance(7U));
			}
			[[nodiscard]] auto cleanup() -> bool override
			{
				auto boundary = process_boundary_lock{ Registry };
				if (!boundary.valid()) {
					return false;
				}
				if (!upgrade_journal_lock(Descriptor, Poisoned)) {
					return false;
				}
				return cleanup_locked();
			}
			[[nodiscard]] auto cleanup_locked() -> bool
			{
				if (!boundary_valid()) {
					return false;
				}
				const auto parentTrash = Neighbourhood / (".bpr-cleanup-" + Record.Token);
				const auto childTrash  = Layout.Parent / ".bpr-cleanup-workspace";
				if (Record.Phase == 0U) {
					if (!absent(Layout.Parent) || !absent(parentTrash) || !advance(6U)) {
						return false;
					}
				}
				if (Record.Phase == 1U) {
					if (ownership_id(Layout.Parent, exact_artifact_kind::directory) != Record.Parent || !workspace_empty_private_directory(Layout.Parent) || !advance(5U)) {
						return false;
					}
				}
				if (Record.Phase == 2U || Record.Phase == 3U || Record.Phase == 7U) {
					if (!directories_match() || ((Record.Phase == 3U || Record.Phase == 7U) && !workspace_marker_names(Layout.Workspace / ".git" / "bpr-owned-workspace", Record)) || !advance(4U)) {
						return false;
					}
				}
				if (Record.Phase == 4U) {
					if (ownership_id(Layout.Parent, exact_artifact_kind::directory) != Record.Parent
						|| !remove_planned(Layout.Workspace, childTrash, Record.Child, true)
						|| !workspace_empty_private_directory(Layout.Parent) || !advance(5U)) {
						return false;
					}
				}
				if (Record.Phase == 5U && (!remove_planned(Layout.Parent, parentTrash, Record.Parent, false) || !advance(6U))) {
					return false;
				}
				if (Record.Phase != 6U || !absent(Layout.Parent) || !absent(parentTrash) || !boundary_valid()) {
					return false;
				}
				return delete_journal(Descriptor, Journal) && sync_workspace_directory(Registry);
			}
			[[nodiscard]] auto directories_match() const -> bool
			{
				return workspace_private_directory(Layout.Parent) && workspace_private_directory(Layout.Workspace)
					&& ownership_id(Layout.Parent, exact_artifact_kind::directory) == Record.Parent
					&& ownership_id(Layout.Workspace, exact_artifact_kind::directory) == Record.Child;
			}
			workspace_record Record;

		private:
			void refresh_identities()
			{
				Layout.ParentIdentity.Opaque    = Record.Parent;
				Layout.WorkspaceIdentity.Opaque = Record.Child;
			}
			[[nodiscard]] static auto remove_planned(const std::filesystem::path& aSource, const std::filesystem::path& aTrash, const ownership_identity& aIdentity, bool aRecursive) -> bool
			{
				if (!absent(aSource)) {
					if (ownership_id(aSource, exact_artifact_kind::directory) != aIdentity || !absent(aTrash)) {
						return false;
					}
					std::error_code error;
					if (!rename_no_replace(aSource, aTrash, error) || !sync_workspace_directory(aSource.parent_path())) {
						return false;
					}
				}
				if (absent(aTrash)) {
					return true;
				}
				workspace_checkpoint(aRecursive ? "child-quarantined" : "parent-quarantined");
				if (!workspace_private_directory(aTrash) || ownership_id(aTrash, exact_artifact_kind::directory) != aIdentity) {
					return false;
				}
				std::error_code error;
				if (aRecursive) {
					static_cast<void>(std::filesystem::remove_all(aTrash, error));
				} else {
					static_cast<void>(std::filesystem::remove(aTrash, error));
				}
				return !error && absent(aTrash) && sync_workspace_directory(aTrash.parent_path());
			}
			std::filesystem::path            Registry;
			std::filesystem::path            Neighbourhood;
			std::filesystem::path            Journal;
			journal_native                   Descriptor = journal_invalid;
			bool                             Poisoned   = false;
			installed_agent_workspace_layout Layout;
		};

		struct workspace_json_options : glz::opts
		{
			// Glaze discovers this option override by its exact library-defined name.
			// NOLINTNEXTLINE(readability-identifier-naming)
			bool validate_trailing_whitespace = true;
			constexpr workspace_json_options() { error_on_missing_keys = true; }
		};
		/// [[BPR-2118]]. Why a record was not loaded: the check, and for
		/// `record_moved` what stood at the recorded path.
		struct workspace_record_problem
		{
			workspace_refusal_check  Check   = workspace_refusal_check::record_malformed;
			workspace_record_finding Finding = workspace_record_finding::none;
		};
		[[nodiscard]] auto record_moved(const ownership_identity& aRecorded, const ownership_identity& aLive) -> std::unexpected<workspace_record_problem>
		{
			const auto finding = aLive == ownership_identity{ } ? workspace_record_finding::missing
				: same_object(aRecorded, aLive)                 ? workspace_record_finding::other_volume
																: workspace_record_finding::replaced;
			return std::unexpected{ workspace_record_problem{ .Check = workspace_refusal_check::record_moved, .Finding = finding } };
		}
		[[nodiscard]] auto workspace_head_text(const std::string_view aHead) -> bool
		{
			return (aHead.size() == 40U || aHead.size() == 64U)
				&& std::ranges::all_of(aHead, [](char aCharacter) { return (aCharacter >= '0' && aCharacter <= '9') || (aCharacter >= 'a' && aCharacter <= 'f'); });
		}
		/// Every line of a record, parsed, with each line's own fields and the
		/// phase chain checked. Identities are left to the caller. \p aEnd is
		/// where the last complete line ends.
		[[nodiscard]] auto parse_workspace_lines(const std::string_view aBytes, const std::string_view aToken, std::size_t& aEnd) -> std::optional<std::vector<workspace_record>>
		{
			std::vector<workspace_record> lines;
			aEnd = 0U;
			while (aEnd < aBytes.size()) {
				const auto end = aBytes.find('\n', aEnd);
				if (end == std::string_view::npos) {
					break;
				}
				workspace_record record;
				const auto*      previous = lines.empty() ? nullptr : &lines.back();
				if (glz::read<workspace_json_options{ }>(record, aBytes.substr(aEnd, end - aEnd))
					|| (record.Version != 1U && record.Version != workspace_record_version)
					|| (previous != nullptr && record.Version != previous->Version)
					|| record.Token != aToken
					|| !workspace_head_text(record.Head)
					|| (record.PreviousHead && (!workspace_head_text(*record.PreviousHead) || record.PreviousHead->size() != record.Head.size()))
					|| std::ranges::any_of(record.Scope, [](auto aId) { return aId == 0U; })
					|| std::ranges::any_of(record.AuthorityFingerprints, [](const auto& aFingerprint) { return std::ranges::all_of(aFingerprint, [](auto aByte) { return aByte == 0U; }); })
					|| (previous != nullptr ? !record_transition(*previous, record) : record.Phase != 0U || record.Parent != ownership_identity{ } || record.Child != ownership_identity{ })) {
					return std::nullopt;
				}
				lines.push_back(std::move(record));
				aEnd = end + 1U;
			}
			if (lines.empty()) {
				return std::nullopt;
			}
			return lines;
		}
		/// \brief RFC-BPR-0096, owner continue-at-latest amendment. The lines
		/// of a moved record that say only where it is now: the lines up to its
		/// first retained one, at the head it moved from last, then its last
		/// line. None when it has not moved or would not be shorter.
		[[nodiscard]] auto compact_workspace_lines(const std::vector<workspace_record>& aLines, const std::string_view aToken) -> std::optional<std::string>
		{
			const auto retained = std::ranges::find(aLines, 7U, &workspace_record::Phase);
			if (aLines.empty() || retained == aLines.end() || aLines.back().Phase != 7U || !aLines.back().PreviousHead
				|| static_cast<std::size_t>(std::distance(aLines.begin(), retained)) + 2U >= aLines.size()) {
				return std::nullopt;
			}
			auto bytes = std::string{ };
			for (auto line = aLines.begin(); line != std::next(retained); ++line) {
				auto earlier         = *line;
				earlier.Head         = *aLines.back().PreviousHead;
				earlier.PreviousHead = std::nullopt;
				std::string text;
				if (glz::write_json(earlier, text)) {
					return std::nullopt;
				}
				bytes += text;
				bytes += '\n';
			}
			std::string last;
			if (glz::write_json(aLines.back(), last)) {
				return std::nullopt;
			}
			bytes += last;
			bytes += '\n';
			// The compacted lines read back as a record whose last line is the
			// same.
			auto       end   = std::size_t{ 0U };
			const auto again = parse_workspace_lines(bytes, aToken, end);
			if (!again || end != bytes.size() || again->back() != aLines.back()) {
				return std::nullopt;
			}
			return bytes;
		}
		auto workspace_ownership::compact() -> bool
		{
			const auto status = journal_stat(Descriptor);
			if (!boundary_valid() || !status || status->Size == 0U || status->Size > maximum_workspace_journal_bytes) {
				return false;
			}
			std::string bytes(static_cast<std::size_t>(status->Size), '\0');
			auto        end = std::size_t{ 0U };
			if (!journal_read(Descriptor, bytes)) {
				return false;
			}
			const auto lines     = parse_workspace_lines(bytes, Record.Token, end);
			const auto compacted = lines && end == bytes.size() && lines->back() == Record ? compact_workspace_lines(*lines, Record.Token) : std::nullopt;
			if (!compacted || compacted->size() >= bytes.size()) {
				return false;
			}
			if (!journal_compact(Descriptor, status->Size, *compacted)) {
				Poisoned = true;
				return false;
			}
			return true;
		}
		enum class journal_compaction_repair : std::uint8_t {
			none,
			/// Back to the old lines, or on to the compacted ones once they lead:
			/// the rest is cut off.
			truncate,
			/// The copy decides: steps 3 to 5 again.
			finish,
		};
		struct journal_compaction
		{
			std::string               Bytes;
			journal_compaction_repair Repair = journal_compaction_repair::none;
		};
		/// \brief The lines a record holds, whatever step of `journal_compact`
		/// a crash stopped, and what makes the file hold only them. None when
		/// the copy that must decide is not whole.
		[[nodiscard]] auto resolve_journal_compaction(const std::string_view aBytes, const std::string_view aToken) -> std::optional<journal_compaction>
		{
			const auto first = aBytes.find(workspace_compaction_marker);
			if (first == std::string_view::npos) {
				return journal_compaction{ .Bytes = std::string{ aBytes } };
			}
			// A whole copy: `%<lines>%` at the end, its lines a record.
			auto copy = std::optional<std::string_view>{ };
			if (aBytes.size() >= 3U && aBytes.back() == workspace_compaction_marker) {
				const auto open = aBytes.rfind(workspace_compaction_marker, aBytes.size() - 2U);
				if (open != std::string_view::npos && open > 0U) {
					const auto lines = aBytes.substr(open + 1U, aBytes.size() - open - 2U);
					auto       end   = std::size_t{ 0U };
					if (!lines.empty() && lines.front() == '{' && lines.size() <= open && parse_workspace_lines(lines, aToken, end) && end == lines.size()) {
						copy = lines;
					}
				}
			}
			if (aBytes.front() == workspace_compaction_marker) {
				if (!copy) {
					return std::nullopt;
				}
				return journal_compaction{ .Bytes = std::string{ *copy }, .Repair = journal_compaction_repair::finish };
			}
			if (copy && aBytes.starts_with(*copy)) {
				return journal_compaction{ .Bytes = std::string{ *copy }, .Repair = journal_compaction_repair::truncate };
			}
			// The copy was being written: the old lines stand.
			return journal_compaction{ .Bytes = std::string{ aBytes.substr(0U, first) }, .Repair = journal_compaction_repair::truncate };
		}
		/// The live identities a record's `Registry`, `Neighbourhood` and `File`
		/// must name, and the mount each is on now.
		struct workspace_record_boundary
		{
			ownership_identity Registry{ };
			ownership_identity Neighbourhood{ };
			ownership_identity File{ };
			std::uint64_t      RegistryDevice      = 0U;
			std::uint64_t      NeighbourhoodDevice = 0U;
			std::uint64_t      FileDevice          = 0U;
		};
		[[nodiscard]] auto live_device(const std::filesystem::path& aPath) -> std::uint64_t
		{
	#if defined(Q_OS_UNIX)
			struct stat information{ };
			return ::lstat(aPath.c_str(), &information) == 0 ? static_cast<std::uint64_t>(information.st_dev) : 0U;
	#else
			const auto identity = exact_identity(aPath, exact_artifact_kind::directory);
			return identity ? identity->Volume : 0U;
	#endif
		}
		/// [[BPR-2118]]. Checks a Version 1 record against the live boundary
		/// and converts its lines to Version 2.
		///
		/// \details On macOS a Version 1 identity holds the mount number the
		/// record was written on, which a restart can renumber. Kind and inode
		/// must still match exactly; a different volume number is accepted
		/// only when every identity in the record carries one and the same
		/// recorded number (the record was written on one mount) and the
		/// registry, neighbourhood and record are on one mount now. The
		/// recorded `Parent` and `Child` move to the neighbourhood's volume,
		/// where they were made. Elsewhere Version 1 and Version 2 identities
		/// are equal, and only the version changes.
		[[nodiscard]] auto upgrade_version_one(std::vector<workspace_record>& aLines, const workspace_record_boundary& aLive) -> std::expected<void, workspace_record_problem>
		{
	#if defined(Q_OS_MACOS)
			std::set<std::uint64_t> volumes;
			for (const auto& line : aLines) {
				for (const auto* identity : { &line.Registry, &line.Neighbourhood, &line.File, &line.Parent, &line.Child }) {
					if (*identity == ownership_identity{ }) {
						continue;
					}
					if ((*identity)[2] != 0U) {
						return std::unexpected{ workspace_record_problem{ } };
					}
					volumes.insert((*identity)[1]);
				}
			}
			const auto oneMountNow = aLive.RegistryDevice != 0U && aLive.RegistryDevice == aLive.NeighbourhoodDevice && aLive.RegistryDevice == aLive.FileDevice;
			if (volumes.size() != 1U || !oneMountNow) {
				return std::unexpected{ workspace_record_problem{ .Check = workspace_refusal_check::record_moved, .Finding = workspace_record_finding::other_volume } };
			}
			const auto moved = [](const ownership_identity& aRecorded, const ownership_identity& aVolume) {
				return aRecorded == ownership_identity{ } ? aRecorded : ownership_identity{ aRecorded[0], aVolume[1], aVolume[2], aRecorded[3] };
			};
			for (auto& line : aLines) {
				if (!same_object(line.Registry, aLive.Registry)) {
					return record_moved(line.Registry, aLive.Registry);
				}
				if (!same_object(line.Neighbourhood, aLive.Neighbourhood)) {
					return record_moved(line.Neighbourhood, aLive.Neighbourhood);
				}
				if (!same_object(line.File, aLive.File)) {
					return record_moved(line.File, aLive.File);
				}
				line.Registry      = aLive.Registry;
				line.Neighbourhood = aLive.Neighbourhood;
				line.File          = aLive.File;
				line.Parent        = moved(line.Parent, aLive.Neighbourhood);
				line.Child         = moved(line.Child, aLive.Neighbourhood);
				line.Version       = workspace_record_version;
			}
	#else
			static_cast<void>(aLive);
			for (auto& line : aLines) {
				line.Version = workspace_record_version;
			}
	#endif
			return { };
		}
		/// Loads a record and checks it against the live registry,
		/// neighbourhood and record file.
		///
		/// \details [[BPR-2118]]. A Version 1 record passes through
		/// `upgrade_version_one`. With \p aUpgrade, which only a caller holding
		/// the record's exclusive lock passes, it is then rewritten in place as
		/// Version 2 lines; otherwise only the returned record is upgraded.
		[[nodiscard]] auto load_workspace_record(journal_native aFd, const std::filesystem::path& aRegistry, const std::filesystem::path& aNeighbourhood, std::string_view aToken,
												 const bool aUpgrade = false) -> std::expected<workspace_record, workspace_record_problem>
		{
			const auto status = journal_stat(aFd);
			if (!status || !status->Private) {
				return std::unexpected{ workspace_record_problem{ .Check = workspace_refusal_check::record_not_private } };
			}
			// A compaction a crash interrupted holds its copy too.
			if (status->Size == 0U || status->Size > maximum_compacting_journal_bytes) {
				return std::unexpected{ workspace_record_problem{ } };
			}
			std::string bytes(static_cast<std::size_t>(status->Size), '\0');
			if (!journal_read(aFd, bytes)) {
				return std::unexpected{ workspace_record_problem{ } };
			}
			if (bytes.front() == workspace_migration_marker) {
				return std::unexpected{ workspace_record_problem{ .Check = workspace_refusal_check::record_cleanup_failed } };
			}
			// RFC-BPR-0096, owner continue-at-latest amendment: the old lines or
			// the compacted ones, and with \p aUpgrade the file is made so.
			const auto compaction = resolve_journal_compaction(bytes, aToken);
			if (!compaction || (compaction->Repair == journal_compaction_repair::none && bytes.size() > maximum_workspace_journal_bytes)) {
				return std::unexpected{ workspace_record_problem{ } };
			}
			if (compaction->Repair != journal_compaction_repair::none && aUpgrade) {
				const auto repaired = compaction->Repair == journal_compaction_repair::finish ? journal_finish_compaction(aFd, compaction->Bytes)
																							  : journal_truncate(aFd, compaction->Bytes.size());
				if (!repaired) {
					return std::unexpected{ workspace_record_problem{ .Check = workspace_refusal_check::record_cleanup_failed } };
				}
				workspace_checkpoint("compact-recovered");
			}
			bytes            = compaction->Bytes;
			auto       end   = std::size_t{ 0U };
			auto       lines = parse_workspace_lines(bytes, aToken, end);
			const auto live  = workspace_record_boundary{
				.Registry            = ownership_id(aRegistry, exact_artifact_kind::directory),
				.Neighbourhood       = ownership_id(aNeighbourhood, exact_artifact_kind::directory),
				.File                = status->File,
				.RegistryDevice      = live_device(aRegistry),
				.NeighbourhoodDevice = live_device(aNeighbourhood),
				.FileDevice          = status->Device,
			};
			if (!lines) {
				return std::unexpected{ workspace_record_problem{ } };
			}
			const auto versionOne = lines->front().Version == 1U;
			if (versionOne) {
				if (auto upgraded = upgrade_version_one(*lines, live); !upgraded) {
					return std::unexpected{ upgraded.error() };
				}
			}
			for (const auto& line : *lines) {
				if (line.Registry != live.Registry) {
					return record_moved(line.Registry, live.Registry);
				}
				if (line.Neighbourhood != live.Neighbourhood) {
					return record_moved(line.Neighbourhood, live.Neighbourhood);
				}
				if (line.File != live.File) {
					return record_moved(line.File, live.File);
				}
			}
			if (versionOne && aUpgrade) {
				std::string rewritten;
				for (const auto& line : *lines) {
					std::string text;
					if (glz::write_json(line, text)) {
						return std::unexpected{ workspace_record_problem{ .Check = workspace_refusal_check::record_cleanup_failed } };
					}
					rewritten += text;
					rewritten += '\n';
				}
				if (!journal_rewrite(aFd, rewritten)) {
					return std::unexpected{ workspace_record_problem{ .Check = workspace_refusal_check::record_cleanup_failed } };
				}
				workspace_checkpoint("journal-upgraded");
			} else if (end != bytes.size() && (compaction->Repair != journal_compaction_repair::none || !journal_truncate(aFd, end))) {
				return std::unexpected{ workspace_record_problem{ } };
			}
			return std::move(lines->back());
		}
		/// [[BPR-1857]]. Records which check refused and where, when asked,
		/// and answers false so a check can return it.
		[[nodiscard]] auto refuse_workspace(workspace_recovery_refusal* aRefusal, const workspace_refusal_check aCheck,
											const std::filesystem::path& aFolder, std::string aAccount = { }) -> bool
		{
			if (aRefusal != nullptr) {
				*aRefusal = workspace_recovery_refusal{ .Check = aCheck, .Folder = aFolder, .Account = std::move(aAccount) };
			}
			return false;
		}
		/// The same, for a check that answers a recovery failure.
		[[nodiscard]] auto refuse_recovery(workspace_recovery_refusal* aRefusal, const workspace_refusal_check aCheck,
										   const std::filesystem::path& aFolder, const workspace_ownership_failure aFailure)
			-> std::unexpected<workspace_ownership_failure>
		{
			static_cast<void>(refuse_workspace(aRefusal, aCheck, aFolder));
			return std::unexpected{ aFailure };
		}
		[[nodiscard]] auto prepare_workspace_neighbourhood(const std::filesystem::path& aPath, workspace_recovery_refusal* aRefusal = nullptr) -> bool
		{
			if (!absent(aPath)) {
				return admit_workspace_object(aPath, true, workspace_refusal_check::neighbourhood_not_private, aRefusal)
					|| refuse_workspace(aRefusal, workspace_refusal_check::neighbourhood_not_private, aPath);
			}
			const auto parent  = aPath.parent_path();
			auto       account = std::string{ };
			if (!workspace_parent_trusted(parent, &account)) {
				return refuse_workspace(aRefusal, workspace_refusal_check::neighbourhood_parent_shared, parent, std::move(account));
			}
			if (!create_workspace_directory(aPath) && absent(aPath)) {
				return refuse_workspace(aRefusal, workspace_refusal_check::neighbourhood_not_created, aPath);
			}
			return (workspace_private_directory(aPath) && sync_workspace_directory(parent))
				|| refuse_workspace(aRefusal, workspace_refusal_check::neighbourhood_not_private, aPath);
		}
		[[nodiscard]] auto prepare_workspace_registry(const std::filesystem::path& aRegistry, const std::filesystem::path& aNeighbourhood,
													  workspace_recovery_refusal* aRefusal = nullptr) -> bool
		{
			if (!(aRegistry.is_absolute() && path_text(aRegistry).size() <= 3500U
				  && path_text(aRegistry).find('\0') == std::string::npos
				  && aRegistry == aRegistry.lexically_normal()
				  && path_text(aNeighbourhood).size() <= 3500U
				  && path_text(aNeighbourhood).find('\0') == std::string::npos
				  && aNeighbourhood.is_absolute() && aNeighbourhood == aNeighbourhood.lexically_normal()
				  && aRegistry != aNeighbourhood
				  && !path_begins_with(aNeighbourhood, aRegistry))) {
				return refuse_workspace(aRefusal, workspace_refusal_check::invalid_path, aNeighbourhood);
			}
			if (!prepare_workspace_neighbourhood(aNeighbourhood, aRefusal)) {
				return false;
			}
			// [[BPR-1870]]. The data folder is not narrowed here: the stores'
			// startup already narrows it when it is the application's own, and
			// this adapter cannot tell that from a folder other programs use.
			if (!workspace_private_directory(aRegistry.parent_path())) {
				return refuse_workspace(aRefusal, workspace_refusal_check::data_folder_not_private, aRegistry.parent_path());
			}
			if (!absent(aRegistry) && !admit_workspace_object(aRegistry, true, workspace_refusal_check::registry_not_private, aRefusal)) {
				return refuse_workspace(aRefusal, workspace_refusal_check::registry_not_private, aRegistry);
			}
			return (make_workspace_root_directory(aRegistry) && sync_workspace_directory(aRegistry.parent_path()))
				|| refuse_workspace(aRefusal, workspace_refusal_check::registry_not_private, aRegistry);
		}
		[[nodiscard]] auto recover_workspaces_locked(const std::filesystem::path& aRegistry, const std::filesystem::path& aNeighbourhood, std::stop_token aStop,
													 workspace_recovery_refusal* aRefusal = nullptr)
			-> std::expected<workspace_recovery_statistics, workspace_ownership_failure>
		{
			workspace_recovery_statistics      result;
			std::vector<std::filesystem::path> records;
			for (const auto& entry : std::filesystem::directory_iterator(aRegistry)) {
				if (aStop.stop_requested()) {
					return std::unexpected{ workspace_ownership_failure::cancelled };
				}
				if (entry.path().filename() == ".git-process-boundary.lock") {
					continue;
				}
				if (records.size() >= maximum_workspace_records) {
					return refuse_recovery(aRefusal, workspace_refusal_check::limit_reached, aRegistry, workspace_ownership_failure::capacity);
				}
				const auto name = entry.path().filename().string();
				if (name.size() != 38U || !name.ends_with(".jsonl") || !std::ranges::all_of(std::string_view{ name }.substr(0U, 32U), [](char aCharacter) { return (aCharacter >= '0' && aCharacter <= '9') || (aCharacter >= 'a' && aCharacter <= 'f'); })) {
					return refuse_recovery(aRefusal, workspace_refusal_check::registry_unexpected_entry, entry.path(), workspace_ownership_failure::repair_required);
				}
				records.push_back(entry.path());
			}
			// Names only identify artifacts that need repair; they never authorize
			// deletion. Missing journals cannot silently reset admission accounting.
			std::size_t inspected = 0U;
			for (const auto& entry : std::filesystem::directory_iterator(aNeighbourhood)) {
				if (aStop.stop_requested()) {
					return std::unexpected{ workspace_ownership_failure::cancelled };
				}
				if (++inspected > 4096U) {
					return refuse_recovery(aRefusal, workspace_refusal_check::limit_reached, aNeighbourhood, workspace_ownership_failure::capacity);
				}
				const auto       name = entry.path().filename().string();
				std::string_view token{ name };
				if (token.starts_with("betterpullreview-agent-")) {
					token.remove_prefix(std::string_view{ "betterpullreview-agent-" }.size());
				} else if (token.starts_with(".bpr-cleanup-")) {
					token.remove_prefix(std::string_view{ ".bpr-cleanup-" }.size());
				} else {
					continue;
				}
				if (!std::ranges::any_of(records, [&](const auto& aPath) { return aPath.stem().string() == token; })) {
					return refuse_recovery(aRefusal, workspace_refusal_check::unrecorded_leftover, entry.path(), workspace_ownership_failure::repair_required);
				}
			}
			// [[BPR-2118]]. Every record is checked before a refusal, so the
			// refusal can say how many there are, not only the first.
			auto refused = std::size_t{ 0U };
			auto refuse  = [&](const workspace_refusal_check aCheck, const std::filesystem::path& aPath, const workspace_record_finding aFinding = workspace_record_finding::none) {
				if (refused++ == 0U && aRefusal != nullptr) {
					aRefusal->Check   = aCheck;
					aRefusal->Folder  = aPath;
					aRefusal->Account = { };
					aRefusal->Finding = aFinding;
				}
			};
			for (const auto& path : records) {
				if (aStop.stop_requested()) {
					return std::unexpected{ workspace_ownership_failure::cancelled };
				}
				if (!admit_workspace_object(path, false, workspace_refusal_check::record_not_private, aRefusal)) {
					refuse(workspace_refusal_check::record_not_private, path);
					continue;
				}
				workspace_descriptor descriptor{ open_journal(path) };
				const auto           fd = descriptor.get();
				if (!descriptor.valid()) {
					refuse(workspace_refusal_check::record_not_private, path);
					continue;
				}
				if (!journal_lock(fd, true)) {
					const auto busy = lock_busy();
					if (!busy) {
						return refuse_recovery(aRefusal, workspace_refusal_check::lock_unavailable, path, workspace_ownership_failure::unavailable);
					}
					++result.Live;
					continue;
				}
				// The exclusive lock is held, so a Version 1 record is rewritten
				// as Version 2 in place.
				auto record = load_workspace_record(fd, aRegistry, aNeighbourhood, path.stem().string(), true);
				if (!record) {
					refuse(record.error().Check, path, record.error().Finding);
					continue;
				}
				// A retained conversation owns this tree even with no live process.
				// Modified/unverifiable retained work is never startup garbage.
				if (record->Phase == 7U) {
					++result.Live;
					continue;
				}
				workspace_ownership owner{ aRegistry, aNeighbourhood, std::move(*record), fd };
				static_cast<void>(descriptor.release());
				if (!owner.cleanup_locked()) {
					refuse(workspace_refusal_check::record_cleanup_failed, path);
					continue;
				}
				++result.Recovered;
			}
			if (refused != 0U) {
				if (aRefusal != nullptr) {
					aRefusal->Count = refused;
				}
				return std::unexpected{ workspace_ownership_failure::repair_required };
			}
			return result;
		}
#endif

		[[nodiscard]] auto parse_comparison_bases(
			const process_success&   aResult,
			const git_hash_algorithm aAlgorithm)
			-> git_process_result<application::git_comparison_base_observation>
		{
			return detail::parse_comparison_bases(aResult.ExitCode, aResult.StandardOutput, aAlgorithm);
		}

		class installed_git_process final
			: public application::git_process_port
		{
		public:
			installed_git_process(
				application::git_installation               aInstallation,
				std::filesystem::path                       aIsolationRoot,
				std::unique_ptr<process_worker>             aWorker,
				std::optional<std::filesystem::path>        aWorkspaceRegistry,
				std::shared_ptr<installed_workspace_owners> aWorkspaceOwners)
				: Installation{ std::move(aInstallation) }
				, IsolationRoot{ std::move(aIsolationRoot) }
				, RepositoriesRoot{ IsolationRoot / "repositories" / "v1" }
				, IncomingRoot{ IsolationRoot / "incoming" / "v1" }
				, TemplatesRoot{ IsolationRoot / "templates" }
				, HooksRoot{ IsolationRoot / "hooks" }
				, Worker{ std::move(aWorker) }
				, WorkspaceRegistry{ std::move(aWorkspaceRegistry) }
				, WorkspaceOwners{ aWorkspaceOwners ? std::move(aWorkspaceOwners) : make_installed_workspace_owners() }
			{
			}

			[[nodiscard]] auto installation() const noexcept
				-> const application::git_installation& override
			{
				return Installation;
			}

			[[nodiscard]] auto pack_spool_path(
				const application::git_operation_identity& aOperation) const
				-> git_process_result<std::filesystem::path> override
			{
				if (
					!application::valid_identity(aOperation)
					|| !private_directory(IncomingRoot)) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				return IncomingRoot
					/ (lower_hex(aOperation.Bytes) + ".pack.part");
			}

			[[nodiscard]] auto initialize_bare_repository(
				const application::git_initialize_repository_request& aRequest,
				const std::stop_token                                 aStop)
				-> git_process_result<void> override
			{
				auto boundary = process_boundary_lock{ IsolationRoot, aStop };
				if (!boundary.valid()) {
					return std::unexpected{
						aStop.stop_requested()
							? git_process_failure::cancelled
							: git_process_failure::invalid_configuration
					};
				}
				const auto initialized = initialize_owned_bare_repository(aRequest, aStop);
				if (!initialized.has_value()) {
					return std::unexpected{ initialized.error() };
				}
				return { };
			}

			[[nodiscard]] auto index_pack(
				const application::git_index_pack_request& aRequest,
				const std::stop_token                      aStop)
				-> git_process_result<
					application::git_index_pack_success> override
			{
				return index_pack_impl(aRequest, aStop, false);
			}

			[[nodiscard]] auto index_sparse_pack(const application::git_index_pack_request& aRequest, std::stop_token aStop)
				-> git_process_result<application::git_index_pack_success> override
			{
				if (aRequest.ExpectedPack.Algorithm != application::git_hash_algorithm::sha1) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				return index_pack_impl(aRequest, aStop, true);
			}

			/// \brief The sparse path's fsck option for the bound installation.
			///
			/// \details `index-pack --fsck-objects` accepts
			/// `<msg-id>=<severity>` only from Git 2.44. Earlier installations
			/// reject the whole option, so they keep the bare form: the sparse
			/// import stays exactly as strict as it is today rather than failing
			/// on every pack.
			[[nodiscard]] auto sparse_fsck_argument() const -> std::string
			{
				if (
					Installation.VersionMajor < 2U
					|| (Installation.VersionMajor == 2U
						&& Installation.VersionMinor < 44U)) {
					return "--fsck-objects";
				}
				// [[BPR-0794]] Blobless packs also omit these special files. Git
				// otherwise requires .gitattributes and prints a missing
				// .gitmodules identity on stdout, refusing a valid sparse import.
				// Only absence is permitted here: present malformed objects keep
				// their error severity, and complete imports retain strict fsck.
				return "--fsck-objects=" + ignored_fsck_message_policy(Installation)
					+ ",gitattributesMissing=ignore,gitmodulesMissing=ignore";
			}

			[[nodiscard]] auto index_pack_impl(const application::git_index_pack_request& aRequest,
											   std::stop_token aStop, bool aSparse) -> git_process_result<application::git_index_pack_success>
			{
				if (
					!application::valid_identity(aRequest.Operation)
					|| !application::valid(aRequest.ExpectedPack)
					|| aRequest.SpoolBytes == 0U
					|| aRequest.MaximumInputBytes < aRequest.SpoolBytes
					|| aRequest.MaximumInputBytes
						> application::maximum_git_pack_input_bytes) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				if (
					!valid_repository(
						aRequest.Repository,
						aRequest.ExpectedPack.Algorithm)) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				const auto spool = pack_spool_path(aRequest.Operation);
				if (!spool.has_value()) {
					return std::unexpected{ spool.error() };
				}
				std::error_code error;
				if (
					!private_regular_file(*spool)
					|| std::filesystem::file_size(*spool, error)
						!= aRequest.SpoolBytes
					|| error) {
					return std::unexpected{
						git_process_failure::standard_input
					};
				}

				auto arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				// [[BPR-0880]] Both paths carry the same closed list of Git's own
				// warning- and information-class message identifiers. `--strict`
				// has taken `<msg-id>=<severity>` since well before the oldest
				// admitted Git, because that is how `fetch-pack` has passed
				// `fetch.fsck.*` down since Git 2.19. `--fsck-objects` only
				// learned the same parameter in Git 2.44, so an older
				// installation keeps the bare option and the stricter behaviour
				// rather than being handed an argument it would reject outright.
				append_arguments(
					arguments,
					"index-pack",
					"--stdin",
					aSparse
						? sparse_fsck_argument()
						: "--strict=" + ignored_fsck_message_policy(Installation));
				if (!aSparse) {
					append_arguments(arguments, "--check-self-contained-and-connected");
				}
				append_arguments(arguments,
								 "--max-input-size="
									 + std::to_string(aRequest.MaximumInputBytes),
								 "--threads=1",
								 "--no-rev-index");
				const auto result = submit(
					process_request{
						.Arguments = std::move(arguments),
						.Input     = file_input{
							.Path  = *spool,
							.Bytes = aRequest.SpoolBytes,
						},
						.Timeout = pack_process_timeout,
						// [[BPR-0846]] --check-self-contained-and-connected exits 1, after
						// writing the pack and reporting it on standard output, only when
						// every object the pack references resolves and some resolve to
						// objects already in the repository. A server that honours `have`
						// lines sends exactly that pack. A missing object or a broken
						// object still dies (128). Exit 1 proves only the pack's direct
						// references, so every caller verifies the full closure with
						// verify_connectivity before it publishes or journals anything.
						.AllowExitOne = !aSparse,
					},
					aStop);
				if (!result.has_value()) {
					// [[BPR-0880]] An error-class object is still refused, but it
					// is refused by name. `process_failure` alone told a reviewer
					// only that some Git command failed somewhere.
					if (result.error() == git_process_failure::nonzero_exit) {
						if (
							const auto refused = refused_fsck_message(
								result.error().Detail);
							!refused.empty()) {
							return std::unexpected{
								git_process_error{
									git_process_failure::unsupported_object,
									std::string{ refused } }
							};
						}
					}
					return std::unexpected{ result.error() };
				}
				const auto expected = "pack\t" + object_text(aRequest.ExpectedPack) + "\n";
				if (result->StandardOutput != expected) {
					return std::unexpected{
						git_process_failure::malformed_output
					};
				}
				if (
					!validate_installed_pack(
						aRequest.Repository,
						aRequest.ExpectedPack,
						*spool,
						aRequest.SpoolBytes)) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				return application::git_index_pack_success{
					.Pack = aRequest.ExpectedPack
				};
			}

			[[nodiscard]] auto inspect_commit(
				const application::git_commit_request& aRequest,
				const std::stop_token                  aStop)
				-> git_process_result<
					application::git_commit_inspection> override
			{
				if (
					!application::valid(aRequest.Commit)) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				if (
					!valid_repository(
						aRequest.Repository,
						aRequest.Commit.Algorithm)) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				const auto commit    = object_text(aRequest.Commit);
				auto       arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(
					arguments,
					"cat-file",
					"--batch-check=%(objectname) %(objecttype)");
				const auto checked = submit(process_request{
												.Arguments           = std::move(arguments),
												.Input               = memory_input{ commit + "\n" + commit + "^1\n" + commit + "^{tree}\n" },
												.StandardOutputLimit = 256U,
											},
											aStop);
				if (!checked) {
					return std::unexpected{ checked.error() };
				}
				const auto lines = split_fields(checked->StandardOutput, '\n');
				if (lines.size() != 3U || !checked->StandardOutput.ends_with('\n')) {
					return std::unexpected{ git_process_failure::malformed_output };
				}
				if (lines[0] == commit + " missing" && lines[1] == commit + "^1 missing" && lines[2] == commit + "^{tree} missing") {
					return std::unexpected{ git_process_failure::object_unavailable };
				}
				if (lines[0] != commit + " commit") {
					return std::unexpected{ git_process_failure::malformed_output };
				}
				constexpr auto commitSuffix = std::string_view{ " commit" };
				const auto     hasParent    = lines[1].ends_with(commitSuffix)
					&& parse_object<application::git_commit_id>(lines[1].substr(0U, lines[1].size() - commitSuffix.size()), aRequest.Commit.Algorithm).has_value();
				if (!hasParent && lines[1] != commit + "^1 missing") {
					return std::unexpected{ git_process_failure::malformed_output };
				}
				// A present commit with a missing root is corruption, distinct from an absent commit.
				if (lines[2] == commit + "^{tree} missing") {
					return std::unexpected{ git_process_failure::nonzero_exit };
				}
				constexpr auto treeSuffix = std::string_view{ " tree" };
				const auto     parsed     = lines[2].ends_with(treeSuffix)
					? parse_object<git_tree_id>(lines[2].substr(0U, lines[2].size() - treeSuffix.size()), aRequest.Commit.Algorithm)
					: std::nullopt;
				if (!parsed) {
					return std::unexpected{ git_process_failure::malformed_output };
				}
				return application::git_commit_inspection{
					.Tree           = *parsed,
					.HasFirstParent = hasParent,
				};
			}

			/// [[BPR-2294]], [[BPR-2321]]. Checks out \p aHead in \p aWorkspace
			/// from the linked clone at \p aClone, writing only what differs.
			///
			/// \details macOS only (APFS `clonefile`). The clone's working tree
			/// is walked once, folder by folder, without following links, and
			/// only along the head's own folders. A folder whose entries are all
			/// in the head's tree at that path, all the way down, is cloned
			/// copy-on-write whole; a folder that holds anything else (ignored,
			/// untracked, a nested repository) is made empty and the walk goes
			/// into it, cloning each of the head's regular files on its own. So
			/// no file the head does not track is copied. More clone calls than
			/// \ref maximum_seed_clone_calls, or than half the head's files,
			/// answer false before anything is cloned. The clone's index is
			/// copied, never shared, and `read-tree --reset` keeps its stat data
			/// wherever its entry is the head's. With `core.checkStat=minimal`
			/// and `core.trustctime=false` in the workspace, a refresh then finds
			/// clean every cloned file the clone had clean, the files that differ
			/// (or were dirty, missing or links) are checked out, and `clean
			/// -ffdx` stays as the last guard. Nothing is written to the clone,
			/// and no Git runs in it. A head with a submodule, a clone on another
			/// volume, or any step that fails answers false, and the caller
			/// checks every file out as before. \p aTrace takes the outcome, each
			/// step's time and the counts.
			/// [[BPR-2345]]. The head's tree is read in Git's own `-z` lines,
			/// whose paths are never quoted; a path still quoted is refused. The
			/// differing files are checked out with `-u`, so the index takes
			/// their stat data; files the final check still finds modified are
			/// checked out once more before the seed gives up, and a failed seed
			/// names its step.
			template <typename TSubmit>
			[[nodiscard]] auto seed_from_linked_clone(const std::filesystem::path& aWorkspace, const std::string& aClone, const std::string& aHead, TSubmit& aSubmit,
													  core::workspace_seed_trace& aTrace, const std::stop_token aStop) -> bool
			{
#if defined(Q_OS_MACOS)
				using seed_clock = std::chrono::steady_clock;
				const auto since = [](const seed_clock::time_point aStart) {
					const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(seed_clock::now() - aStart).count();
					return static_cast<std::uint32_t>(std::clamp<std::chrono::milliseconds::rep>(elapsed, 0, std::numeric_limits<std::uint32_t>::max()));
				};
				const auto count = [](const std::size_t aValue) {
					return static_cast<std::uint32_t>(std::min<std::size_t>(aValue, std::numeric_limits<std::uint32_t>::max()));
				};
				auto step          = seed_clock::now();
				aTrace             = core::workspace_seed_trace{ };
				aTrace.Outcome     = core::workspace_seed_outcome::refused;
				const auto root    = resolve_canonical_existing(path_from_text(aClone));
				const auto objects = checkout_objects(aClone);
				if (!root || !objects) {
					return false;
				}
				const auto      index = objects->parent_path() / "index";
				std::error_code error;
				const auto      status = std::filesystem::symlink_status(index, error);
				if (error || status.type() != std::filesystem::file_type::regular || std::filesystem::file_size(index, error) > 1024ULL * 1024ULL * 1024ULL || error) {
					return false;
				}
				auto run = [&](std::vector<std::string> aArguments, const bool aExitOne = false, std::string aInput = { }) {
					auto arguments = workspace_git_arguments(aWorkspace, HooksRoot);
					arguments.insert(arguments.end(), std::make_move_iterator(aArguments.begin()), std::make_move_iterator(aArguments.end()));
					return aSubmit(process_request{ .Arguments = std::move(arguments), .Input = memory_input{ std::move(aInput) }, .Timeout = pack_process_timeout, .StandardOutputLimit = 64U * 1024U * 1024U, .AllowExitOne = aExitOne }, aStop);
				};
				// [[BPR-2345]]. A failed seed names the step it failed at.
				const auto failed = [&](const core::workspace_seed_step aStep) {
					aTrace.Outcome = core::workspace_seed_outcome::failed;
					aTrace.Step    = aStep;
					return false;
				};
				using seed_step = core::workspace_seed_step;

				// The head's tree, folders included, read in the workspace: each
				// folder's entries by name, as a folder, a regular file or a link.
				// [[BPR-2345]]. Git's own `-z` lines (`<mode> SP <type> SP <oid>
				// TAB <path>`), whose paths are never quoted: `--format`'s
				// `%(path)` is quoted as `core.quotePath` says even with `-z`, so
				// a file named with `ø` was filed under a folder named `"dir`.
				const auto listing = run({ "ls-tree", "-r", "-t", "-z", aHead });
				if (!listing) {
					return failed(seed_step::list);
				}
				auto folders = std::unordered_map<std::string, std::unordered_map<std::string, char>>{ };
				folders[std::string{ }];
				auto files = std::size_t{ 0U };
				for (std::size_t at = 0U; at < listing->StandardOutput.size();) {
					const auto end   = listing->StandardOutput.find('\0', at);
					const auto entry = std::string_view{ listing->StandardOutput }.substr(at, end == std::string::npos ? std::string::npos : end - at);
					at               = end == std::string::npos ? listing->StandardOutput.size() : end + 1U;
					const auto space = entry.find(' ');
					const auto tab   = entry.find('\t');
					if (space == std::string_view::npos || tab == std::string_view::npos || space > tab || tab + 1U == entry.size()) {
						return failed(seed_step::list);
					}
					const auto mode = entry.substr(0U, space);
					const auto path = entry.substr(tab + 1U);
					// A path still quoted would be filed under the wrong folder: a
					// later Git that quotes these lines too is no cache, openly.
					if (path.front() == '"') {
						return false;
					}
					// A submodule's folder in the clone is a repository of its
					// own: never cloned into a workspace.
					const auto kind = mode == "040000" ? 'd' : mode == "100644" || mode == "100755" ? 'f'
						: mode == "120000"                                                          ? 'l'
																									: '\0';
					if (kind == '\0') {
						return false;
					}
					const auto slash  = path.rfind('/');
					const auto parent = slash == std::string_view::npos ? std::string_view{ } : path.substr(0U, slash);
					const auto name   = slash == std::string_view::npos ? path : path.substr(slash + 1U);
					if (name.empty() || name == "." || name == ".." || std::ranges::equal(name, std::string_view{ ".git" }, [](char aLeft, char aRight) { return std::tolower(static_cast<unsigned char>(aLeft)) == aRight; })) {
						return false;
					}
					folders[std::string{ parent }].emplace(name, kind);
					if (kind == 'd') {
						folders.try_emplace(std::string{ path });
					} else {
						++files;
					}
				}
				aTrace.FilesWritten = count(files);

				// The clone's folders along the head's, listed once, links not
				// followed. A folder is pure when everything in it is the head's
				// entry of the same kind, all the way down; the clone's root holds
				// `.git`, and never is.
				struct walked_folder
				{
					bool                                      Pure = true;
					std::vector<std::pair<std::string, char>> Present;
				};
				// A folder's entry, as a path from the root.
				const auto child = [](const std::string& aFolder, const std::string& aName) {
					if (aFolder.empty()) {
						return aName;
					}
					auto path = aFolder;
					path += '/';
					path += aName;
					return path;
				};
				auto walked  = std::unordered_map<std::string, walked_folder>{ };
				auto order   = std::vector<std::string>{ };
				auto pending = std::vector<std::string>{ std::string { } };
				while (!pending.empty()) {
					if (aStop.stop_requested()) {
						return failed(seed_step::walk);
					}
					auto folder = std::move(pending.back());
					pending.pop_back();
					const auto& head  = folders.at(folder);
					auto&       state = walked[folder];
					state.Pure        = !folder.empty();
					for (std::filesystem::directory_iterator it{ folder.empty() ? *root : *root / folder, error }, last; !error && it != last; it.increment(error)) {
						const auto name  = it->path().filename().native();
						const auto found = head.find(name);
						const auto type  = it->symlink_status(error).type();
						if (error) {
							break;
						}
						const auto kind = type == std::filesystem::file_type::directory ? 'd' : type == std::filesystem::file_type::regular ? 'f'
							: type == std::filesystem::file_type::symlink                                                                   ? 'l'
																																			: '\0';
						if (found == head.end() || found->second != kind) {
							state.Pure = false;
							continue;
						}
						state.Present.emplace_back(name, kind);
						if (kind == 'd') {
							pending.push_back(child(folder, name));
						}
					}
					if (error) {
						return failed(seed_step::walk);
					}
					order.push_back(std::move(folder));
				}
				// Children were listed after their parents: in reverse, each
				// folder's purity is final before its parent's is decided.
				for (auto folder = order.rbegin(); folder != order.rend(); ++folder) {
					auto& state = walked.at(*folder);
					for (const auto& [name, kind] : state.Present) {
						if (state.Pure && kind == 'd' && !walked.at(child(*folder, name)).Pure) {
							state.Pure = false;
						}
					}
				}
				// What to make and clone, parents first: a pure folder whole, an
				// impure one made empty with its regular files cloned one by one.
				// Links, and what the clone lacks, are checked out.
				const auto limit = std::min(maximum_seed_clone_calls, files / 2U);
				auto       plan  = std::vector<std::pair<std::string, char>>{ };
				auto       calls = std::size_t{ 0U };
				pending.assign(1U, std::string{ });
				while (!pending.empty()) {
					auto folder = std::move(pending.back());
					pending.pop_back();
					if (!folder.empty()) {
						plan.emplace_back(folder, 'm');
					}
					for (const auto& [name, kind] : walked.at(folder).Present) {
						auto path = child(folder, name);
						if (kind == 'd' && !walked.at(path).Pure) {
							pending.push_back(std::move(path));
						} else if (kind != 'l') {
							plan.emplace_back(std::move(path), kind);
							++calls;
						}
					}
					if (calls > limit) {
						// So spread out that cloning would cost more than checking
						// every file out.
						aTrace.WalkMilliseconds = since(step);
						aTrace.Outcome          = core::workspace_seed_outcome::too_spread;
						return false;
					}
				}
				aTrace.WalkMilliseconds = since(step);

				step = seed_clock::now();
				if (!std::filesystem::copy_file(index, aWorkspace / ".git" / "index", std::filesystem::copy_options::overwrite_existing, error) || error) {
					return failed(seed_step::clone);
				}
				std::filesystem::permissions(aWorkspace / ".git" / "index", std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace, error);
				for (const auto& [path, kind] : plan) {
					const auto target = aWorkspace / path;
					if (kind == 'm') {
						if (!std::filesystem::create_directory(target, error) || error) {
							return failed(seed_step::clone);
						}
						continue;
					}
					if (::clonefile((*root / path).c_str(), target.c_str(), CLONE_NOFOLLOW | CLONE_NOOWNERCOPY) != 0) {
						// Another volume, or no clone support: the rest is checked out.
						break;
					}
					++(kind == 'd' ? aTrace.FoldersCloned : aTrace.FilesCloned);
				}
				aTrace.CloneMilliseconds = since(step);

				step = seed_clock::now();
				if (!run({ "config", "--local", "core.checkStat", "minimal" }) || !run({ "config", "--local", "core.trustctime", "false" })) {
					return failed(seed_step::read_tree);
				}
				if (!run({ "read-tree", "--reset", aHead })) {
					std::filesystem::remove(aWorkspace / ".git" / "index", error);
					return failed(seed_step::read_tree);
				}
				// An entry the clone marked skip-worktree or assume-unchanged
				// would hide a missing or different file from the refresh.
				const auto tags = run({ "ls-files", "-v", "-z" });
				if (!tags) {
					return failed(seed_step::read_tree);
				}
				if (!all_index_entries_checked(tags->StandardOutput)) {
					aTrace.Outcome = core::workspace_seed_outcome::refused;
					return false;
				}
				if (!run({ "update-index", "-q", "--refresh" }, true)) {
					return failed(seed_step::refresh);
				}
				const auto differing = run({ "diff-files", "--name-only", "-z" });
				if (!differing) {
					return failed(seed_step::refresh);
				}
				aTrace.RefreshMilliseconds = since(step);

				// [[BPR-2345]]. `-u`: the index takes the written files' stat
				// data. Without it an entry kept the clone's, and a file written
				// at another size (an LFS pointer where the clone holds the
				// content) read as modified, unhashed, at the final check.
				const auto write = [&](std::string aPaths) {
					return aPaths.empty() || run({ "checkout-index", "--force", "-u", "-z", "--stdin" }, false, std::move(aPaths)).has_value();
				};
				step                = seed_clock::now();
				aTrace.FilesWritten = count(static_cast<std::size_t>(std::ranges::count(differing->StandardOutput, '\0')));
				if (!write(differing->StandardOutput)) {
					return failed(seed_step::checkout);
				}
				aTrace.CheckoutMilliseconds = since(step);

				// The last guard: unless the clone changed between the walk and
				// the clones, `clean` finds nothing. The files just written carry
				// new stat data: the index takes it, hashing only them.
				step               = seed_clock::now();
				const auto cleaned = run({ "clean", "-ffdx" });
				if (!cleaned) {
					return failed(seed_step::clean);
				}
				aTrace.Cleaned = count(static_cast<std::size_t>(std::ranges::count(cleaned->StandardOutput, '\n')));
				if (!run({ "update-index", "-q", "--refresh" }, true)) {
					return failed(seed_step::clean);
				}
				aTrace.CleanMilliseconds = since(step);
				// The tree is the head's, and nothing else is in it. [[BPR-2345]]:
				// files still modified are checked out once more and checked
				// again before the seed gives up.
				auto modified  = run({ "diff-files", "--name-only", "-z" });
				auto untracked = run({ "ls-files", "--others", "-z" });
				if (modified && untracked && untracked->StandardOutput.empty() && !modified->StandardOutput.empty()) {
					aTrace.Rewritten = count(static_cast<std::size_t>(std::ranges::count(modified->StandardOutput, '\0')));
					if (!write(modified->StandardOutput) || !run({ "update-index", "-q", "--refresh" }, true)) {
						return failed(seed_step::verify);
					}
					modified  = run({ "diff-files", "--name-only", "-z" });
					untracked = run({ "ls-files", "--others", "-z" });
				}
				if (!modified || !untracked || !modified->StandardOutput.empty() || !untracked->StandardOutput.empty()) {
					if (modified && untracked) {
						aTrace.Modified  = count(static_cast<std::size_t>(std::ranges::count(modified->StandardOutput, '\0')));
						aTrace.Untracked = count(static_cast<std::size_t>(std::ranges::count(untracked->StandardOutput, '\0')));
					}
					return failed(seed_step::verify);
				}
				aTrace.Outcome = core::workspace_seed_outcome::seeded;
				return true;
#else
				static_cast<void>(aWorkspace);
				static_cast<void>(aClone);
				static_cast<void>(aHead);
				static_cast<void>(aSubmit);
				static_cast<void>(aTrace);
				static_cast<void>(aStop);
				return false;
#endif
			}

			[[nodiscard]] auto materialize_agent_workspace(
				const application::git_agent_workspace_request& aRequest,
				const std::stop_token                           aStop)
				-> git_process_result<application::owned_agent_workspace> override
			{
				auto boundary = process_boundary_lock{ IsolationRoot, aStop };
				if (!boundary.valid()) {
					return std::unexpected{
						aStop.stop_requested()
							? git_process_failure::cancelled
							: git_process_failure::invalid_configuration
					};
				}
				const auto& materialization = aRequest.Materialization;
				const auto& head            = materialization.Session.Binding.HeadOid;
				// [[BPR-2295]]. What the log says of this workspace: the branch
				// taken and, on a failure, the Git command and Git's words.
				auto       trace       = core::workspace_trace{ };
				auto       lastFailure = std::optional<std::pair<git_process_error, core::workspace_git_command>>{ };
				const auto report      = [&]() {
					if (aRequest.Source.Trace) {
						*aRequest.Source.Trace = trace;
					}
				};
				const auto algorithm = head.algorithm() == core::git_hash_algorithm::sha1
					? git_hash_algorithm::sha1
					: git_hash_algorithm::sha256;
				const auto isolation = canonical_existing(IsolationRoot);
				auto       parent    = canonical_existing(materialization.ParentDirectory);
				if (
					!application::valid(materialization)
					|| (head.algorithm() != core::git_hash_algorithm::sha1
						&& head.algorithm() != core::git_hash_algorithm::sha256)
					|| !valid_repository(aRequest.Repository, algorithm)
					|| !isolation.has_value() || !parent.has_value()
					|| !private_directory(*parent)
					|| path_begins_with(*parent, *isolation)
					|| path_begins_with(*isolation, *parent)) {
					return std::unexpected{ git_process_failure::invalid_request };
				}

				const auto headText = std::string{ core::canonical_hex(head).view() };
				const auto name     = "bpr-agent-"
					+ std::to_string(materialization.ApplicationSession.value()) + "-"
					+ std::to_string(materialization.Session.Id.value()) + "-"
					+ headText.substr(0U, 16U);
				auto                                                 destination = (*parent / name).lexically_normal();
				auto                                                 identity    = std::optional<exact_artifact_identity>{ };
				std::unique_ptr<installed_agent_workspace_ownership> workspaceOwner;
				if (WorkspaceRegistry) {
					auto prepared = prepare_installed_agent_workspace_ownership(*WorkspaceRegistry, materialization, aStop);
					if (!prepared) {
						return std::unexpected{ git_process_error{
							prepared.error() == workspace_ownership_failure::cancelled ? git_process_failure::cancelled : git_process_failure::invalid_repository,
							"Disposable workspace ownership needs repair or has reached its limit." } };
					}
					workspaceOwner = std::move(*prepared);
					parent         = workspaceOwner->layout().Parent;
					destination    = workspaceOwner->layout().Workspace;
					// [[BPR-2118]]. The journal's durable identity, which the
					// retained conversation keeps as its DirectoryIdentity.
					identity = exact_directory_identity(workspaceOwner->layout().WorkspaceIdentity);
					if (!identity || ownership_id(destination, exact_artifact_kind::directory) != workspaceOwner->layout().WorkspaceIdentity.Opaque || !empty_private_directory(destination)) {
						return std::unexpected{ git_process_failure::invalid_repository };
					}
				} else {
					std::error_code presenceError;
					const auto      destinationStatus = std::filesystem::symlink_status(
						destination,
						presenceError);
					if (
						destination.parent_path() != *parent
						|| (presenceError
							&& presenceError
								!= std::errc::no_such_file_or_directory)
						|| (!presenceError
							&& destinationStatus.type()
								!= std::filesystem::file_type::not_found)) {
						return std::unexpected{ git_process_failure::invalid_request };
					}

					if (!make_private_directory(destination)) {
						return std::unexpected{ git_process_failure::invalid_repository };
					}
					identity = exact_identity(
						destination,
						exact_artifact_kind::directory);
					if (!identity.has_value()) {
						return std::unexpected{ git_process_failure::invalid_repository };
					}
				}
				auto       ownedPath = destination;
				const auto cleanup   = [&]() {
					if (workspaceOwner) {
						return workspaceOwner->cleanup();
					}
					return quarantine_and_remove_exact(
						ownedPath,
						*identity,
						true);
				};
				const auto fail = [&](git_process_error aFailure)
					-> git_process_result<application::owned_agent_workspace> {
					static_cast<void>(cleanup());
					// A failure a Git command returned names that command and
					// its words; one this adapter decided names neither.
					const auto fromGit = lastFailure && lastFailure->first == aFailure;
					trace.Command      = fromGit ? lastFailure->second : core::workspace_git_command::none;
					trace.GitError     = fromGit ? core::classify_workspace_git_error(aFailure.Detail) : core::workspace_git_error::none;
					report();
					return std::unexpected{ std::move(aFailure) };
				};

				const auto submitWorkspace = [&](process_request aProcess, const std::stop_token aToken) {
					if (workspaceOwner) {
						aProcess.WorkspaceGuard = workspaceOwner->layout().Guard;
					}
					const auto command = workspace_command_of(aProcess.Arguments);
					auto       result  = submit(std::move(aProcess), aToken);
					if (!result) {
						lastFailure.emplace(result.error(), command);
					}
					return result;
				};
				auto initArguments = std::vector<std::string>{
					"-c",
					"core.fsync=all",
					"-c",
					"core.fsyncMethod=fsync",
					"-c",
					"core.hooksPath=" + path_text(HooksRoot),
					"-c",
					"credential.helper=",
					"-c",
					"credential.interactive=never",
					"-c",
					"submodule.recurse=false",
					"-c",
					"filter.lfs.required=false",
					"-c",
					"filter.lfs.smudge=",
					"-c",
					"filter.lfs.clean=",
					"init",
					"--quiet",
					"--template=" + path_text(TemplatesRoot),
				};
				if (algorithm == git_hash_algorithm::sha256) {
					initArguments.emplace_back("--object-format=sha256");
				}
				append_arguments(initArguments, "--", path_text(destination));
				const auto initialized = submitWorkspace(
					process_request{
						.Arguments = std::move(initArguments),
						.Timeout   = pack_process_timeout,
					},
					aStop);
				if (!initialized.has_value()) {
					return fail(initialized.error());
				}

				// [[BPR-1751]], RFC-BPR-0092 Q7. With a linked clone the
				// workspace borrows that clone's history read-only, through
				// Git's alternates list: one line naming the clone's objects
				// folder. Nothing is written to the clone, and the workspace has
				// no remote, so the agent's tools can read the history and blame
				// without reaching the reviewer's remotes.
				auto borrowed      = std::optional<std::string>{ };
				auto cloneBoundary = std::string{ };
				if (materialization.HistoryClone) {
					const auto objects = checkout_objects(path_text(*materialization.HistoryClone));
					if (!objects) {
						return fail(git_process_error{ git_process_failure::invalid_request, "The linked clone has no objects folder this workspace can borrow history from." });
					}
					borrowed = path_text(*objects) + "\n";
					if (!write_private_file(destination / ".git" / "objects" / "info" / "alternates", *borrowed)) {
						return fail(git_process_failure::invalid_repository);
					}
					// [[BPR-2246]]. Alternates lend objects, not the clone's
					// shallow list: a shallow clone's history ends where its
					// boundary commits are, and a walk past them reads parents
					// it never fetched. The workspace ends its history where the
					// clone's ends, so Git in it, and the retained copy below,
					// stop there too.
					const auto cloneShallow = shallow_boundary(objects->parent_path() / "shallow", algorithm == git_hash_algorithm::sha1 ? 40U : 64U);
					if (cloneShallow && !cloneShallow->empty() && !write_private_file(destination / ".git" / "shallow", *cloneShallow)) {
						return fail(git_process_failure::invalid_repository);
					}
					if (cloneShallow) {
						cloneBoundary = *cloneShallow;
					}
				}
				// Whether the workspace already reads an object, through its
				// borrowed history or its own packs.
				const auto present = [&](const std::string& aObject) -> bool {
					auto probe = workspace_git_arguments(destination, HooksRoot);
					append_arguments(probe, "cat-file", "-e", aObject + "^{commit}");
					const auto answered = submitWorkspace(process_request{ .Arguments = std::move(probe), .AllowExitOne = true }, aStop);
					return answered.has_value() && answered->ExitCode == 0;
				};

				const auto packHashBytes = algorithm == git_hash_algorithm::sha1 ? 40U : 64U;
				auto       arguments     = std::vector<std::string>{ };
				const auto baseText      = std::string{ core::canonical_hex(materialization.Session.Binding.BaseOid).view() };
				auto       shallow       = false;
				auto       checkedOut    = false;
				if (aRequest.Source.PullRequestFiles) {
					// [[BPR-1873]]. A sparse review with no clone: the agent sees
					// only the pull request's files. The head's commit and trees
					// come from the cache, the files' blobs from the host; a
					// sparse checkout of exactly those paths leaves the rest of
					// the head absent and `git status` clean. Shallow at the head.
					trace.Source      = core::workspace_source::pull_request_files;
					const auto& files = *aRequest.Source.PullRequestFiles;
					if (borrowed || aRequest.Source.Delta || files.size() > application::maximum_pull_request_workspace_files) {
						return fail(git_process_failure::invalid_request);
					}
					auto rootTree = common_git_arguments(aRequest.Repository, HooksRoot);
					append_arguments(rootTree, "rev-parse", "--verify", headText + "^{tree}");
					const auto root = submitWorkspace(process_request{ .Arguments = std::move(rootTree), .StandardOutputLimit = 128U }, aStop);
					if (!root.has_value()) {
						return fail(root.error());
					}
					auto listTrees = common_git_arguments(aRequest.Repository, HooksRoot);
					append_arguments(listTrees, "ls-tree", "-r", "-d", "--format=%(objectname)", headText);
					const auto trees = submitWorkspace(
						process_request{ .Arguments = std::move(listTrees), .Timeout = pack_process_timeout, .StandardOutputLimit = 64U * 1024U * 1024U }, aStop);
					if (!trees.has_value()) {
						return fail(trees.error());
					}
					arguments = workspace_git_arguments(destination, HooksRoot);
					append_arguments(arguments, "pack-objects", "--delta-base-offset", "--non-empty", "--",
									 path_text(destination / ".git" / "objects" / "pack" / "pack"));
					const auto packed = submitWorkspace(
						process_request{
							.Arguments   = std::move(arguments),
							.Input       = memory_input{ headText + "\n" + root->StandardOutput + trees->StandardOutput },
							.Timeout     = pack_process_timeout,
							.Environment = { { "GIT_ALTERNATE_OBJECT_DIRECTORIES", quoted_object_alternate(aRequest.Repository / "objects") } },
						},
						aStop);
					if (!packed.has_value()) {
						return fail(packed.error());
					}
					auto total    = std::size_t{ 0U };
					auto patterns = std::string{ };
					for (const auto& file : files) {
						total += file.Bytes.size();
						const auto blobText = std::string{ core::canonical_hex(file.Blob).view() };
						if (total > application::maximum_pull_request_workspace_bytes || file.Path.empty() || file.Path.find('\n') != std::string::npos
							|| (file.Mode != 0100644U && file.Mode != 0100755U && file.Mode != 0120000U)) {
							return fail(git_process_failure::invalid_request);
						}
						auto store = workspace_git_arguments(destination, HooksRoot);
						append_arguments(store, "hash-object", "-w", "--stdin");
						const auto stored = submitWorkspace(
							process_request{ .Arguments = std::move(store), .Input = memory_input{ std::string{ file.Bytes.begin(), file.Bytes.end() } }, .StandardOutputLimit = 128U },
							aStop);
						if (!stored.has_value() || stored->StandardOutput != blobText + "\n") {
							return fail(stored.has_value() ? git_process_error{ git_process_failure::object_unavailable, "A pull request file does not match its blob.\n" }
														   : stored.error());
						}
						// One literal path per line: anchored, with every pattern
						// character escaped.
						patterns += '/';
						for (const auto character : file.Path) {
							if (character == '\\' || character == '*' || character == '?' || character == '[' || character == ']' || character == '!' || character == '#'
								|| character == ' ') {
								patterns += '\\';
							}
							patterns += character;
						}
						patterns += '\n';
					}
					std::error_code infoError;
					const auto      info = destination / ".git" / "info";
					if ((!std::filesystem::is_directory(info, infoError) && !make_private_directory(info)) || !private_directory(info)
						|| !write_private_file(info / "sparse-checkout", patterns)
						|| !write_private_file(destination / ".git" / "shallow", headText + "\n")) {
						return fail(git_process_failure::invalid_repository);
					}
					arguments = workspace_git_arguments(destination, HooksRoot);
					append_arguments(arguments, "config", "--local", "core.sparseCheckout", "true");
					if (const auto configured = submitWorkspace(process_request{ .Arguments = std::move(arguments) }, aStop); !configured.has_value()) {
						return fail(configured.error());
					}
					arguments = workspace_git_arguments(destination, HooksRoot);
					append_arguments(arguments, "read-tree", "--reset", "-u", headText);
					if (const auto read = submitWorkspace(process_request{ .Arguments = std::move(arguments), .Timeout = pack_process_timeout }, aStop); !read.has_value()) {
						return fail(read.error());
					}
					shallow    = true;
					checkedOut = true;
				} else if (borrowed && present(headText)) {
					// The clone already holds the head: nothing to copy.
					trace.Source        = core::workspace_source::borrowed;
					trace.CloneHeldHead = true;
				} else if (materialization.HeadFromClone) {
					trace.Source = core::workspace_source::head_from_clone;
					// [[BPR-1772]]. Asked for the clone's head only: the
					// review's cache is not a fallback, because a sparse one
					// cannot supply the head and the host fetches what the clone
					// lacks next ([[BPR-1873]]).
					return fail(git_process_error{ git_process_failure::object_unavailable, "The linked clone does not hold the head.\n" });
				} else if (aRequest.Source.Delta) {
					// [[BPR-1873]]. A sparse review's cache holds the head's
					// commit and trees but no blobs and no parents. The delta
					// holds what the borrowed clone lacks of the head: indexed
					// here, the workspace reads the head's whole history through
					// the clone and its own pack, and is never shallow.
					trace.Source          = core::workspace_source::delta;
					const auto&     delta = *aRequest.Source.Delta;
					std::error_code deltaError;
					if (
						!borrowed || delta.Head != head || !delta.Pack.is_absolute() || delta.Bytes == 0U
						|| delta.Bytes > application::maximum_git_pack_input_bytes
						|| !std::filesystem::is_regular_file(delta.Pack, deltaError) || deltaError
						|| std::filesystem::file_size(delta.Pack, deltaError) != delta.Bytes || deltaError) {
						return fail(git_process_failure::invalid_request);
					}
					arguments = workspace_git_arguments(destination, HooksRoot);
					append_arguments(
						arguments,
						"index-pack",
						"--stdin",
						sparse_fsck_argument(),
						"--max-input-size=" + std::to_string(delta.Bytes),
						"--threads=1",
						"--no-rev-index");
					const auto indexedDelta = submitWorkspace(
						process_request{
							.Arguments = std::move(arguments),
							.Input     = file_input{
								.Path  = delta.Pack,
								.Bytes = delta.Bytes,
							},
							.Timeout = pack_process_timeout,
						},
						aStop);
					if (!indexedDelta.has_value()) {
						return fail(indexedDelta.error());
					}
					// The head's commit and tree must now be readable.
					arguments = workspace_git_arguments(destination, HooksRoot);
					append_arguments(arguments, "cat-file", "--batch-check=%(objectname) %(objecttype)");
					const auto held = submitWorkspace(
						process_request{ .Arguments = std::move(arguments), .Input = memory_input{ headText + "\n" + headText + "^{tree}\n" } },
						aStop);
					if (!held.has_value() || !held->StandardOutput.starts_with(headText + " commit\n") || !held->StandardOutput.ends_with(" tree\n")
						|| held->StandardOutput.find("missing") != std::string::npos) {
						return fail(git_process_error{ git_process_failure::object_unavailable, "The fetched objects do not complete the head.\n" });
					}
				} else {
					// [[BPR-1940]]. Git makes its temporary pack in its primary
					// object directory. Keep that work inside the exactly owned
					// workspace, so cancellation cannot leave a tmp_pack in the
					// strictly inventoried source cache. Read cache objects only.
					trace.Source = core::workspace_source::cache_copy;
					arguments    = workspace_git_arguments(destination, HooksRoot);
					append_arguments(
						arguments,
						"pack-objects",
						"--revs",
						"--delta-base-offset",
						"--non-empty",
						"--",
						path_text(destination / ".git" / "objects" / "pack" / "pack"));
					// Borrowing a clone that holds the base, only what the base
					// lacks is copied; its history is read from the clone.
					const auto excludeBase = borrowed && baseText != headText && present(baseText);
					// [[BPR-1752]]. Otherwise the base the cache holds is
					// copied too, so the brief's `git diff BASE...HEAD` works when
					// the base is not an ancestor of the head.
					auto cacheHasBase = false;
					if (!excludeBase && baseText != headText) {
						auto probe = common_git_arguments(aRequest.Repository, HooksRoot);
						append_arguments(probe, "cat-file", "-e", baseText + "^{commit}");
						const auto answered = submitWorkspace(process_request{ .Arguments = std::move(probe), .AllowExitOne = true }, aStop);
						cacheHasBase        = answered.has_value() && answered->ExitCode == 0;
					}
					auto tips = headText + "\n";
					if (excludeBase) {
						tips += "^" + baseText + "\n";
					} else if (cacheHasBase) {
						tips += baseText + "\n";
					}
					// Check connectivity, including blobs, before asking pack-objects
					// to copy anything. Git's quiet walk returns a bounded result.
					const auto check = [&] {
						auto walk = workspace_git_arguments(destination, HooksRoot);
						append_arguments(walk, "rev-list", "--objects", "--quiet", "--missing=error", "--stdin");
						return submitWorkspace(
							process_request{
								.Arguments   = std::move(walk),
								.Input       = memory_input{ tips },
								.Timeout     = pack_process_timeout,
								.Environment = { { "GIT_ALTERNATE_OBJECT_DIRECTORIES", quoted_object_alternate(aRequest.Repository / "objects") } },
							},
							aStop);
					};
					auto connected = check();
					if (!connected && connected.error().Code == git_process_failure::nonzero_exit && !aStop.stop_requested()) {
						// [[BPR-2295]]. A partial history can still supply a complete
						// snapshot at each tip. Verify again at the shallow boundary.
						auto ends = cloneBoundary + headText + "\n";
						if (cacheHasBase) {
							ends += baseText + "\n";
						}
						if (!write_private_file(destination / ".git" / "shallow", ends)) {
							return fail(git_process_failure::invalid_repository);
						}
						shallow      = true;
						trace.Source = core::workspace_source::cache_copy_shallow;
						connected    = check();
					}
					if (!connected) {
						return fail(connected.error());
					}
					const auto packed = submitWorkspace(
						process_request{
							.Arguments   = std::move(arguments),
							.Input       = memory_input{ std::move(tips) },
							.Timeout     = pack_process_timeout,
							.Environment = { { "GIT_ALTERNATE_OBJECT_DIRECTORIES", quoted_object_alternate(aRequest.Repository / "objects") } },
						},
						aStop);
					if (
						!packed.has_value()
						|| packed->StandardOutput.size() != packHashBytes + 1U
						|| packed->StandardOutput.back() != '\n'
						|| !valid_fixed_hex(
							std::string_view{ packed->StandardOutput }.substr(0U, packHashBytes),
							packHashBytes)) {
						return fail(
							packed.has_value()
								? git_process_failure::malformed_output
								: packed.error());
					}
				}

				// [[BPR-2294]]. On APFS, a linked clone's working tree is the
				// cache for the head's files: its folders are cloned copy-on-
				// write, its index seeds the workspace's, and only the files
				// that differ from the head are written.
				if (!checkedOut && borrowed && !materialization.HistoryCloneManaged
					&& seed_from_linked_clone(destination, path_text(*materialization.HistoryClone), headText, submitWorkspace, trace.Seed, aStop)) {
					checkedOut = true;
				}
				// [[BPR-2321]]. A seed that was tried and fell back names the full
				// checkout's time and what its clean removed; [[BPR-2345]] apart
				// from the seed's own.
				const auto fellBack  = trace.Seed.Outcome != core::workspace_seed_outcome::none && !checkedOut;
				const auto checkout  = std::chrono::steady_clock::now();
				const auto sinceStep = [](const std::chrono::steady_clock::time_point aStart) {
					const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - aStart).count();
					return static_cast<std::uint32_t>(std::clamp<std::chrono::milliseconds::rep>(elapsed, 0, std::numeric_limits<std::uint32_t>::max()));
				};
				if (!checkedOut) {
					// A seed that stopped part way leaves the clone's index, whose
					// entries would keep its flags and stat data.
					std::error_code seedError;
					static_cast<void>(std::filesystem::remove(destination / ".git" / "index", seedError));
					if (seedError) {
						return fail(git_process_failure::invalid_repository);
					}
					arguments = workspace_git_arguments(destination, HooksRoot);
					append_arguments(arguments, "read-tree", "--reset", headText);
					const auto indexed = submitWorkspace(
						process_request{
							.Arguments = std::move(arguments),
							.Timeout   = pack_process_timeout,
						},
						aStop);
					if (!indexed.has_value()) {
						return fail(indexed.error());
					}
					arguments = workspace_git_arguments(destination, HooksRoot);
					append_arguments(arguments, "checkout-index", "--all", "--force");
					const auto materialized = submitWorkspace(
						process_request{
							.Arguments = std::move(arguments),
							.Timeout   = pack_process_timeout,
						},
						aStop);
					if (!materialized.has_value()) {
						return fail(materialized.error());
					}
					const auto cleaning = std::chrono::steady_clock::now();
					if (fellBack) {
						trace.Seed.FallbackCheckoutMilliseconds = sinceStep(checkout);
					}
					// A seed that stopped part way may have left a clone's
					// untracked files behind.
					arguments = workspace_git_arguments(destination, HooksRoot);
					append_arguments(arguments, "clean", "-ffdx");
					const auto cleaned = submitWorkspace(process_request{ .Arguments = std::move(arguments), .Timeout = pack_process_timeout, .StandardOutputLimit = 64U * 1024U * 1024U }, aStop);
					if (!cleaned.has_value()) {
						return fail(cleaned.error());
					}
					if (fellBack) {
						trace.Seed.FallbackCleanMilliseconds = sinceStep(cleaning);
						trace.Seed.FallbackCleaned           = static_cast<std::uint32_t>(std::min<std::size_t>(static_cast<std::size_t>(std::ranges::count(cleaned->StandardOutput, '\n')), std::numeric_limits<std::uint32_t>::max()));
					}
				}
				if (!write_private_file(destination / ".git" / "HEAD", headText + "\n")) {
					return fail(git_process_failure::invalid_repository);
				}

				std::error_code hooksError;
				static_cast<void>(std::filesystem::remove_all(
					destination / ".git" / "hooks",
					hooksError));
				if (hooksError) {
					return fail(git_process_failure::invalid_repository);
				}

				arguments = workspace_git_arguments(destination, HooksRoot);
				append_arguments(arguments, "rev-parse", "--verify", "HEAD^{commit}");
				const auto verifiedHead = submitWorkspace(
					process_request{ .Arguments = std::move(arguments) },
					aStop);
				if (
					!verifiedHead.has_value()
					|| verifiedHead->StandardOutput != headText + "\n") {
					return fail(
						verifiedHead.has_value()
							? git_process_failure::malformed_output
							: verifiedHead.error());
				}

				arguments = workspace_git_arguments(destination, HooksRoot);
				append_arguments(arguments, "config", "--local", "--get-regexp", "^remote\\.");
				const auto remotes = submitWorkspace(
					process_request{
						.Arguments    = std::move(arguments),
						.AllowExitOne = true,
					},
					aStop);
				if (
					!remotes.has_value() || remotes->ExitCode != 1
					|| !remotes->StandardOutput.empty()) {
					return fail(
						remotes.has_value()
							? git_process_failure::invalid_repository
							: remotes.error());
				}

				if (materialization.RetainForSession && borrowed) {
					// [[BPR-2289]]. A retained workspace keeps borrowing the
					// clone's history, as a disposable one does. It used to pack
					// everything reachable from the head into its own store and
					// drop the alternates line: on a large repository that is the
					// repository's whole history (7 GB) per workspace, and minutes
					// before the agent starts. A reattach checks that the borrowed
					// store still holds the head and the base, and copies them
					// from the review's cache when it does not.
					auto tips = headText + "\n";
					if (baseText != headText && present(baseText)) {
						tips += baseText + "\n";
					}
					// The walk reads commits only (the clone's commit-graph when
					// it has one), never every object of the history.
					auto walk = workspace_git_arguments(destination, HooksRoot);
					append_arguments(walk, "rev-list", "--quiet", "--stdin");
					const auto walked = submitWorkspace(process_request{ .Arguments = std::move(walk), .Input = memory_input{ tips }, .Timeout = pack_process_timeout }, aStop);
					// [[BPR-2246]]. Git could not walk the head's history
					// through the clone: an ancestor is missing (a borrowed
					// store that has gone, a fetch that never brought it). The
					// workspace's history ends at the head and the base the
					// clone does hold, instead of the run stopping on history it
					// does not need.
					if (!walked && walked.error().Code == git_process_failure::nonzero_exit && !aStop.stop_requested()) {
						if (!write_private_file(destination / ".git" / "shallow", tips)) {
							return fail(git_process_failure::invalid_repository);
						}
					} else if (!walked) {
						return fail(walked.error());
					}
				}
				std::error_code topologyError;
				// The only alternates entry a workspace may hold is the one it
				// wrote for the linked clone.
				const auto alternatesFile = destination / ".git" / "objects" / "info" / "alternates";
				const auto unsafeTopology = (borrowed ? !read_exact_file(alternatesFile, *borrowed)
													  : std::filesystem::exists(alternatesFile, topologyError))
					|| topologyError
					|| std::filesystem::exists(
												destination / ".git" / "objects" / "info" / "http-alternates",
												topologyError)
					|| topologyError
					|| std::filesystem::exists(
												destination / ".git" / "worktrees",
												topologyError)
					|| topologyError
					|| std::filesystem::exists(
												destination / ".git" / "hooks",
												topologyError)
					|| topologyError;
				if (
					unsafeTopology || !private_directory(destination / ".git")
					|| !read_exact_file(destination / ".git" / "HEAD", headText + "\n")) {
					return fail(git_process_failure::invalid_repository);
				}

				// [[BPR-2246]]. A resumed session asks for the base only when
				// this copy holds it: a shallow clone may lend the head alone.
				const auto baseHeld      = materialization.RetainForSession && !shallow && present(baseText);
				auto       sparseMissing = std::optional<std::string>{ };
				if (materialization.RetainForSession && shallow) {
					arguments = workspace_git_arguments(destination, HooksRoot);
					append_arguments(arguments, "rev-list", "--objects", "--no-object-names", "--missing=print", headText);
					const auto listed  = submitWorkspace(process_request{ .Arguments = std::move(arguments), .Timeout = pack_process_timeout, .StandardOutputLimit = 64U * 1024U * 1024U }, aStop);
					const auto missing = listed ? workspace_missing_objects(listed->StandardOutput, packHashBytes) : std::nullopt;
					if (!missing) {
						return fail(listed ? git_process_error{ git_process_failure::object_unavailable } : listed.error());
					}
					sparseMissing.emplace();
					for (const auto& object : *missing) {
						*sparseMissing += "?" + object + "\n";
					}
				}
				const auto marker = "bpr-agent-workspace-v1:"
					+ std::to_string(materialization.ApplicationSession.value()) + ":"
					+ std::to_string(materialization.Session.Id.value()) + ":" + headText
					+ "\n";
				if (!write_private_file(destination / ".git" / "bpr-owned-workspace", marker)) {
					return fail(git_process_failure::invalid_repository);
				}
				if (workspaceOwner && !workspaceOwner->mark_ready(materialization.RetainForSession)) {
					return fail(git_process_failure::invalid_repository);
				}
				auto owned = application::owned_agent_workspace{
					.Workspace = application::prepared_workspace{
						.Policy         = core::agent_workspace_policy::disposable_review_workspace,
						.PinnedHead     = head,
						.Path           = path_text(destination),
						.Cleanliness    = application::checkout_cleanliness::clean,
						.BorrowsHistory = borrowed.has_value(),
						.Shallow        = shallow,
					},
					.ApplicationSession = materialization.ApplicationSession,
					.Authority          = materialization.Authority,
					.Session            = materialization.Session.Id,
					.ParentDirectory    = *parent,
					.OwnershipMarker    = marker,
					.DirectoryIdentity  = workspace_directory_identity(*identity),
					.LifetimeGuard      = workspaceOwner ? std::optional{ workspaceOwner->layout().Guard } : std::nullopt,
				};
				owned.SparseMissingObjects = std::move(sparseMissing);
				if (baseHeld) {
					owned.RequiredBase = materialization.Session.Binding.BaseOid;
				}
				if (workspaceOwner) {
					const auto lock = std::scoped_lock{ WorkspaceOwners->Mutex };
					WorkspaceOwners->Owners.emplace(owned.LifetimeGuard->Path, std::make_pair(owned, std::move(workspaceOwner)));
				}
				report();
				return owned;
			}

			/// \brief [[BPR-2289]]. The one alternates line a retained workspace
			/// may carry: an absolute, canonical objects folder outside it.
			[[nodiscard]] static auto borrowed_store_line(const std::filesystem::path& aFile, const std::filesystem::path& aWorkspace)
				-> std::optional<std::string>
			{
				std::error_code error;
				if (!private_regular_file(aFile) || std::filesystem::file_size(aFile, error) > 4096U || error) {
					return std::nullopt;
				}
				std::ifstream input{ aFile, std::ios::binary };
				auto          text = std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
				if (input.bad() || text.size() < 2U || text.back() != '\n' || std::ranges::count(text, '\n') != 1) {
					return std::nullopt;
				}
				// A store that has gone (the clone moved or was removed) is still
				// the line the workspace wrote; the reattach repairs it.
				const auto store = path_from_text(text.substr(0U, text.size() - 1U));
				if (!store.is_absolute() || store.lexically_normal() != store || store.filename() != "objects" || path_begins_with(store, aWorkspace)
					|| (!absent(store) && (resolve_canonical_existing(store) != store || !std::filesystem::is_directory(store, error) || error))) {
					return std::nullopt;
				}
				return text;
			}

			/// \brief [[BPR-2289]]. Copies the head and the base from the review's
			/// cache into a retained workspace whose borrowed store no longer holds
			/// them, ending its history there. On any failure the workspace's
			/// alternates line and shallow list are put back as they were.
			[[nodiscard]] auto repair_borrowed_workspace(const std::filesystem::path& aWorkspace, const std::filesystem::path& aRepository,
														 const core::git_commit_oid& aHead, const std::string& aTips, const std::string& aBorrowed,
														 const std::stop_token aStop) -> bool
			{
				const auto algorithm = aHead.algorithm() == core::git_hash_algorithm::sha1 ? git_hash_algorithm::sha1 : git_hash_algorithm::sha256;
				if (aStop.stop_requested() || !valid_repository(aRepository, algorithm)) {
					return false;
				}
				// Every tip must be in the cache: a sparse cache that lacks the
				// head's blobs fails the pack below and changes nothing.
				auto held = common_git_arguments(aRepository, HooksRoot);
				append_arguments(held, "cat-file", "--batch-check=%(objecttype)");
				auto commits = std::string{ };
				for (auto count = std::ranges::count(aTips, '\n'); count > 0; --count) {
					commits += "commit\n";
				}
				const auto answered = submit(process_request{ .Arguments = std::move(held), .Input = memory_input{ aTips }, .StandardOutputLimit = 1024U }, aStop);
				if (!answered || answered->StandardOutput != commits) {
					return false;
				}
				const auto git       = aWorkspace / ".git";
				const auto shallow   = git / "shallow";
				const auto alternate = git / "objects" / "info" / "alternates";
				auto       before    = std::optional<std::string>{ };
				if (!absent(shallow)) {
					std::ifstream input{ shallow, std::ios::binary };
					before = std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
					if (input.bad()) {
						return false;
					}
				}
				const auto restore = [&] {
					static_cast<void>(write_private_file(alternate, aBorrowed));
					if (before) {
						static_cast<void>(write_private_file(shallow, *before));
					} else {
						std::error_code ignored;
						static_cast<void>(std::filesystem::remove(shallow, ignored));
					}
					return false;
				};
				std::error_code removeError;
				if (!std::filesystem::remove(alternate, removeError) || removeError || !write_private_file(shallow, aTips)) {
					return restore();
				}
				const auto packed = workspace_git(aWorkspace, { "pack-objects", "--revs", "--delta-base-offset", "--non-empty", "--", path_text(git / "objects" / "pack" / "pack") }, aStop, false, aTips,
												  std::pair{ std::string{ "GIT_ALTERNATE_OBJECT_DIRECTORIES" }, quoted_object_alternate(aRepository / "objects") });
				return packed.has_value() ? true : restore();
			}

			[[nodiscard]] auto inspect_agent_workspace(const application::owned_agent_workspace& aWorkspace, const std::filesystem::path& aRepository,
													   const std::stop_token aStop)
				-> git_process_result<application::owned_agent_workspace> override
			{
				auto boundary = process_boundary_lock{ IsolationRoot, aStop };
				if (!boundary.valid() || !application::valid(aWorkspace) || !aWorkspace.LifetimeGuard || !WorkspaceRegistry) {
					return std::unexpected(git_process_failure::invalid_request);
				}
				return inspect_agent_workspace_locked(aWorkspace, aRepository, false, aStop);
			}

			/// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24.
			/// The refs one move writes in its workspace: the head it moves to,
			/// written before the checkout and deleted last; the head before
			/// any reconcile, while one is in progress; and the workspace as it
			/// was, kept after the move.
			static constexpr std::string_view move_target_ref  = "refs/bpr/move-target";
			static constexpr std::string_view move_restore_ref = "refs/bpr/move-restore";
			[[nodiscard]] static auto         pre_move_ref(const std::string_view aOld) -> std::string { return "refs/bpr/pre-move/" + std::string{ aOld }; }
			static constexpr std::string_view wip_identity = "BetterPullReview";
			static constexpr std::string_view wip_subject  = "BetterPullReview: work in progress before moving to the latest head";
			/// A pull-request-files workspace's sparse patterns before a move
			/// rewrote them, kept while the move is unfinished.
			static constexpr std::string_view sparse_backup_name = "bpr-sparse-checkout.pre-move";

			/// \brief The objects \p aHead lacks in a partial-history
			/// workspace, as `SparseMissingObjects` keeps them: Git's own
			/// `?<object>` lines.
			[[nodiscard]] auto sparse_missing_manifest(const std::filesystem::path& aWorkspace, const std::string& aHead, const std::stop_token aStop) -> git_process_result<std::string>
			{
				const auto listed = workspace_git(aWorkspace, { "rev-list", "--objects", "--no-object-names", "--missing=print", aHead }, aStop);
				if (!listed) {
					return std::unexpected(listed.error());
				}
				const auto missing = workspace_missing_objects(listed->StandardOutput, aHead.size());
				if (!missing) {
					return std::unexpected(git_process_failure::object_unavailable);
				}
				auto manifest = std::string{ };
				for (const auto& object : *missing) {
					manifest += "?" + object + "\n";
				}
				return manifest;
			}

			/// Puts back the sparse patterns a move rewrote, when it kept them.
			[[nodiscard]] static auto restore_sparse_patterns(const std::filesystem::path& aWorkspace) -> bool
			{
				const auto dot    = aWorkspace / ".git";
				const auto backup = dot / sparse_backup_name;
				if (absent(backup)) {
					return true;
				}
				std::error_code error;
				std::filesystem::rename(backup, dot / "info" / "sparse-checkout", error);
				return !error && sync_workspace_directory(dot / "info") && sync_workspace_directory(dot);
			}
			[[nodiscard]] static auto drop_sparse_backup(const std::filesystem::path& aWorkspace) -> bool
			{
				const auto      backup = aWorkspace / ".git" / sparse_backup_name;
				std::error_code error;
				static_cast<void>(std::filesystem::remove(backup, error));
				return !error && absent(backup);
			}
			/// Adds \p aHeads to the workspace's `.git/shallow` list.
			[[nodiscard]] static auto add_shallow_heads(const std::filesystem::path& aWorkspace, const std::vector<std::string>& aHeads) -> bool
			{
				const auto shallow = aWorkspace / ".git" / "shallow";
				auto       text    = std::string{ };
				if (!absent(shallow)) {
					std::error_code error;
					if (!std::filesystem::is_regular_file(shallow, error) || error || std::filesystem::file_size(shallow, error) > 1024U * 1024U || error) {
						return false;
					}
					std::ifstream input{ shallow, std::ios::binary };
					text = std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
					if (input.bad() || (!text.empty() && text.back() != '\n')) {
						return false;
					}
				}
				auto added = false;
				for (const auto& head : aHeads) {
					if (text.find(head + "\n") == std::string::npos) {
						text += head + "\n";
						added = true;
					}
				}
				return !added || write_private_file(shallow, text);
			}
			/// One pull request file's sparse pattern: anchored, with every
			/// pattern character escaped.
			static void append_sparse_pattern(std::string& aPatterns, const std::string_view aPath)
			{
				aPatterns += '/';
				for (const auto character : aPath) {
					if (character == '\\' || character == '*' || character == '?' || character == '[' || character == ']' || character == '!' || character == '#' || character == ' ') {
						aPatterns += '\\';
					}
					aPatterns += character;
				}
				aPatterns += '\n';
			}

			/// \brief The command-scope configuration one Git command in a
			/// retained workspace runs with: the fixed overrides, and every
			/// driver the workspace's configuration names disabled.
			/// \details The agent can write the workspace's `.git/config`, its
			/// includes and its attributes, and Git reads them whatever it is
			/// told; command scope outranks them. Git itself lists the key
			/// names, through includes, immediately before each command, under
			/// the fixed overrides; listing runs nothing. A configuration the
			/// core refuses (a configured hook) runs no command at all.
			[[nodiscard]] auto workspace_git_environment(const std::filesystem::path& aWorkspace, const std::stop_token aStop)
				-> git_process_result<std::vector<std::pair<std::string, std::string>>>
			{
				auto listing = workspace_git_arguments(aWorkspace, HooksRoot);
				append_arguments(listing, "config", "--list", "--name-only", "--includes", "-z");
				const auto listed = submit(
					process_request{ .Arguments = std::move(listing), .StandardOutputLimit = 1024U * 1024U, .Environment = command_scope_environment(core::fixed_workspace_git_overrides()) },
					aStop);
				if (!listed) {
					return std::unexpected(listed.error());
				}
				const auto isolation = core::plan_workspace_git_isolation(listed->StandardOutput);
				if (isolation.Refusal != core::workspace_git_refusal::none) {
					return std::unexpected(git_process_error{ git_process_failure::invalid_repository, "the workspace's Git configuration names a program BetterPullReview does not run" });
				}
				return command_scope_environment(isolation.Overrides);
			}

			/// Git in a retained workspace, isolated from the configuration the
			/// agent can write (`workspace_git_environment`), with the fixed
			/// identity a move's own commits carry. Every Git command in a
			/// workspace an agent has run in goes through here; \p aAlternate
			/// lends the review's cache to a copy. The runner takes at most 64
			/// arguments; each command says what it needs (no signing, no
			/// autostash) as its own flags too.
			[[nodiscard]] auto workspace_git(const std::filesystem::path& aWorkspace, std::initializer_list<std::string_view> aArguments, const std::stop_token aStop,
											 const bool aAllowExitOne = false, std::string aInput = { }, std::optional<std::pair<std::string, std::string>> aAlternate = std::nullopt,
											 const bool aAllowStandardError = false) -> process_result
			{
				auto arguments = workspace_git_arguments(aWorkspace, HooksRoot);

				auto environment = workspace_git_environment(aWorkspace, aStop);
				if (!environment) {
					return std::unexpected(environment.error());
				}
				if (aAlternate) {
					environment->push_back(std::move(*aAlternate));
				}
				for (const auto setting : { "user.name=BetterPullReview", "user.email=agent-workspace@betterpullreview.invalid" }) {
					append_arguments(arguments, "-c", setting);
				}
				for (const auto argument : aArguments) {
					arguments.emplace_back(argument);
				}
				return submit(
					process_request{ .Arguments = std::move(arguments), .Input = memory_input{ std::move(aInput) }, .Timeout = pack_process_timeout, .StandardOutputLimit = 64U * 1024U * 1024U, .AllowExitOne = aAllowExitOne, .Environment = std::move(*environment), .AllowStandardError = aAllowStandardError },
					aStop);
			}

			/// The value of each of the move's in-progress refs, empty when
			/// absent. Read as the loose files `update-ref` writes, without a
			/// process: no agent runs, and nothing packs refs, while a move is
			/// unfinished, and a borrowed store that has gone cannot fail it.
			[[nodiscard]] static auto move_refs(const std::filesystem::path& aWorkspace) -> std::optional<std::pair<std::string, std::string>>
			{
				const auto read = [&](const std::string_view aRef) -> std::optional<std::string> {
					const auto file = aWorkspace / ".git" / std::filesystem::path{ aRef };
					if (absent(file)) {
						return std::string{ };
					}
					std::error_code error;
					if (!std::filesystem::is_regular_file(file, error) || error || std::filesystem::file_size(file, error) > 128U || error) {
						return std::nullopt;
					}
					std::ifstream input{ file, std::ios::binary };
					auto          text = std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
					if (input.bad() || text.empty() || text.back() != '\n' || !workspace_head_text(std::string_view{ text }.substr(0U, text.size() - 1U))) {
						return std::nullopt;
					}
					text.pop_back();
					return text;
				};
				auto target  = read(move_target_ref);
				auto restore = read(move_restore_ref);
				if (!target || !restore) {
					return std::nullopt;
				}
				return std::pair{ std::move(*target), std::move(*restore) };
			}

			/// Replaces the ownership marker whole: a temporary file, then a rename.
			[[nodiscard]] static auto write_workspace_marker(const std::filesystem::path& aWorkspace, const std::string& aMarker) -> bool
			{
				const auto git    = aWorkspace / ".git";
				const auto marker = git / "bpr-owned-workspace";
				if (read_exact_file(marker, aMarker)) {
					return true;
				}
				const auto next = git / "bpr-owned-workspace.next";
				if (!write_private_file(next, aMarker)) {
					return false;
				}
				std::error_code error;
				std::filesystem::rename(next, marker, error);
				return !error && sync_workspace_directory(git) && read_exact_file(marker, aMarker);
			}

			/// Puts a workspace back at \p aOld as it was before a move that did
			/// not reach its journal line: a rebase is aborted, the work comes
			/// back from `refs/bpr/pre-move/<old>` with its edits uncommitted
			/// again, and the in-progress refs go. \p aCrashed also removes the
			/// index lock the killed Git left.
			///
			/// A partial-history workspace (\p aPartial) lacks blobs Git's
			/// checkout and reset would verify, so it is put back with
			/// single-tree reads, which do not, and HEAD set directly.
			[[nodiscard]] auto undo_workspace_move(const std::filesystem::path& aWorkspace, const std::string& aOld, const std::pair<std::string, std::string>& aRefs,
												   const bool aCrashed, const bool aPartial, const std::stop_token aStop) -> bool
			{
				const auto git = aWorkspace / ".git";
				if (aCrashed) {
					std::error_code error;
					static_cast<void>(std::filesystem::remove(git / "index.lock", error));
				}
				// The old head's sparse patterns come back before any checkout
				// of it.
				if (!aPartial && !restore_sparse_patterns(aWorkspace)) {
					return false;
				}
				if (!absent(git / "rebase-merge") || !absent(git / "rebase-apply")) {
					if (!workspace_git(aWorkspace, { "rebase", "--abort" }, aStop) && !workspace_git(aWorkspace, { "rebase", "--quit" }, aStop)) {
						return false;
					}
				}
				const auto& [target, restore] = aRefs;
				if (aPartial) {
					// While the work is put back, its own paths join the old
					// patterns, so files outside them are written too; the old
					// patterns are exact again once it is.
					const auto backup = git / sparse_backup_name;
					if (!absent(backup) && !target.empty() && !restore.empty()) {
						std::error_code error;
						if (!private_regular_file(backup) || std::filesystem::file_size(backup, error) > 16U * 1024U * 1024U || error) {
							return false;
						}
						std::ifstream input{ backup, std::ios::binary };
						auto          patterns = std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
						const auto    changed  = workspace_git(aWorkspace, { "diff-tree", "-r", "--name-only", "-z", "--no-renames", aOld, pre_move_ref(aOld) }, aStop);
						if (input.bad() || !changed) {
							return false;
						}
						for (const auto name : split_fields(changed->StandardOutput, '\0')) {
							if (!name.empty()) {
								append_sparse_pattern(patterns, name);
							}
						}
						if (!write_private_file(git / "info" / "sparse-checkout", patterns)) {
							return false;
						}
					} else if (!restore_sparse_patterns(aWorkspace)) {
						return false;
					}
					if (!target.empty()) {
						const auto back = restore.empty() ? aOld : pre_move_ref(aOld);
						if (!workspace_git(aWorkspace, { "read-tree", "--reset", "-u", back }, aStop, false, { }, std::nullopt, true)
							|| !workspace_git(aWorkspace, { "update-ref", "--no-deref", "HEAD", back }, aStop)) {
							return false;
						}
					}
					if ((!restore.empty() && !workspace_git(aWorkspace, { "reset", "--quiet", "--mixed", restore }, aStop, false, { }, std::nullopt, true))
						|| !restore_sparse_patterns(aWorkspace)) {
						return false;
					}
				} else {
					if (!target.empty()) {
						const auto back = restore.empty() ? aOld : pre_move_ref(aOld);
						if (!workspace_git(aWorkspace, { "checkout", "--quiet", "--force", "--detach", back }, aStop)) {
							return false;
						}
					}
					if (!restore.empty() && !workspace_git(aWorkspace, { "reset", "--quiet", "--mixed", restore }, aStop)) {
						return false;
					}
				}
				return (restore.empty() || workspace_git(aWorkspace, { "update-ref", "-d", move_restore_ref }, aStop))
					&& (target.empty() || workspace_git(aWorkspace, { "update-ref", "-d", move_target_ref }, aStop));
			}

			/// \brief RFC-BPR-0096, owner continue-at-latest amendment,
			/// 2026-11-24. Finishes or undoes a move a crash interrupted.
			///
			/// \details The journal decides: a line at the target means the
			/// workspace was checked out there, so the marker is finished and the
			/// refs go (forward); otherwise the workspace goes back to the
			/// journal's head (back). The caller holds the registry's boundary.
			[[nodiscard]] auto recover_workspace_move(const std::filesystem::path& aWorkspace, const workspace_record& aRecord, const std::pair<std::string, std::string>& aRefs,
													  const bool aPartial, const std::stop_token aStop) -> bool
			{
				if (!aRefs.first.empty() && aRefs.first == aRecord.Head) {
					return write_workspace_marker(aWorkspace, workspace_marker(aRecord, aRecord.Head)) && drop_sparse_backup(aWorkspace)
						&& (aRefs.second.empty() || workspace_git(aWorkspace, { "update-ref", "-d", move_restore_ref }, aStop))
						&& workspace_git(aWorkspace, { "update-ref", "-d", move_target_ref }, aStop);
				}
				return undo_workspace_move(aWorkspace, aRecord.Head, aRefs, true, aPartial, aStop) && write_workspace_marker(aWorkspace, workspace_marker(aRecord, aRecord.Head));
			}

			/// \p aRegistryHeld: the caller already holds the registry's
			/// boundary, as a move does.
			[[nodiscard]] auto inspect_agent_workspace_locked(const application::owned_agent_workspace& aWorkspace, const std::filesystem::path& aRepository,
															  const bool aRegistryHeld, const std::stop_token aStop)
				-> git_process_result<application::owned_agent_workspace>
			{
				const auto path    = std::filesystem::path{ aWorkspace.Workspace.Path };
				const auto journal = std::filesystem::path{ aWorkspace.LifetimeGuard->Path };
				if (journal.parent_path() != *WorkspaceRegistry || journal.extension() != ".jsonl"
					|| !workspace_private_directory(path) || !private_regular_file(path / ".git" / "bpr-owned-workspace")) {
					return std::unexpected(git_process_failure::invalid_repository);
				}
				workspace_descriptor descriptor{ open_journal(journal) };
				if (!descriptor.valid()) {
					return std::unexpected(git_process_failure::invalid_repository);
				}
				// [[BPR-2118]]. The journal is checked against the live paths
				// first; the identities the conversation stored must then name
				// what it records, and the reattached workspace carries the
				// journal's durable identities from here on.
				auto record = load_workspace_record(descriptor.get(), *WorkspaceRegistry, aWorkspace.ParentDirectory.parent_path(), journal.stem().string());
				if (!record || record->Phase != 7U || ownership_id(path, exact_artifact_kind::directory) != record->Child
					|| ownership_id(journal, exact_artifact_kind::regular_file) != record->File
					|| !retained_identity_names(aWorkspace.DirectoryIdentity.Opaque, record->Child)
					|| !retained_identity_names(aWorkspace.LifetimeGuard->FileIdentity, record->File)) {
					return std::unexpected(git_process_failure::invalid_repository);
				}
				auto reattached                        = aWorkspace;
				reattached.DirectoryIdentity.Opaque    = record->Child;
				reattached.LifetimeGuard->FileIdentity = record->File;
				const auto  stored                     = std::string{ core::canonical_hex(*aWorkspace.Workspace.PinnedHead).view() };
				const auto& authority                  = aWorkspace.Authority;
				const auto  expectedScope              = std::array<std::uint64_t, 10U>{ record->Scope[0], authority.Host.value(), authority.Repository.value(), authority.PullRequest.value(), aWorkspace.Session.value(), authority.Profile.value(), authority.ProfileRevision.value(), authority.Account.value(), authority.Viewer.value(), authority.Number.value() };
				// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24: a
				// conversation may be one move behind its journal, when the app
				// stopped after the move and before the conversation was stored.
				const auto behind = record->PreviousHead && stored == *record->PreviousHead && stored != record->Head;
				if (record->Scope != expectedScope || (record->Head != stored && !behind)
					|| aWorkspace.OwnershipMarker != workspace_marker(*record, stored)
					|| !workspace_marker_names(path / ".git" / "bpr-owned-workspace", *record)
					|| record->AuthorityFingerprints[0] != authority.HostAuthority.bytes()
					|| record->AuthorityFingerprints[1] != authority.Cache.bytes()
					|| record->AuthorityFingerprints[2] != authority.Scope.bytes()) {
					return std::unexpected(git_process_failure::invalid_repository);
				}
				const auto head = record->Head;
				{
					const auto refs = move_refs(path);
					if (!refs) {
						return std::unexpected(git_process_failure::invalid_repository);
					}
					if (!refs->first.empty() || !refs->second.empty()) {
						auto registryBoundary = std::optional<process_boundary_lock>{ };
						if (!aRegistryHeld) {
							registryBoundary.emplace(*WorkspaceRegistry, aStop);
						}
						if ((registryBoundary && !registryBoundary->valid()) || !recover_workspace_move(path, *record, *refs, aWorkspace.Workspace.Shallow, aStop)) {
							return std::unexpected(git_process_failure::invalid_repository);
						}
					}
				}
				if (!read_exact_file(path / ".git" / "bpr-owned-workspace", workspace_marker(*record, head))) {
					return std::unexpected(git_process_failure::invalid_repository);
				}
				if (behind) {
					const auto moved = core::parse_git_commit_oid(head);
					if (!moved) {
						return std::unexpected(git_process_failure::invalid_repository);
					}
					reattached.Workspace.PinnedHead = *moved;
					reattached.OwnershipMarker      = workspace_marker(*record, head);
				}

				if (!absent(path / ".git" / "objects" / "info" / "http-alternates")) {
					return std::unexpected(git_process_failure::invalid_repository);
				}
				// [[BPR-2289]]. A retained workspace borrows the linked clone's
				// history through one alternates line naming an objects folder
				// outside it. Anything else there is refused, as before.
				const auto alternatesFile = path / ".git" / "objects" / "info" / "alternates";
				auto       borrowedLine   = std::optional<std::string>{ };
				if (!absent(alternatesFile)) {
					borrowedLine = borrowed_store_line(alternatesFile, path);
					if (!borrowedLine) {
						return std::unexpected(git_process_failure::invalid_repository);
					}
				}
				if (!aWorkspace.Workspace.Shallow) {
					// Continuation needs the pinned commits and their root trees, not
					// an inventory of every object in their history. Agent edits stay intact.
					auto input    = head + "^{commit}\n" + head + "^{tree}\nHEAD^{commit}\nHEAD^{tree}\n";
					auto expected = std::string{ "commit\ntree\ncommit\ntree\n" };
					auto tips     = head + "\n";
					if (aWorkspace.RequiredBase) {
						const auto base = std::string{ core::canonical_hex(*aWorkspace.RequiredBase).view() };
						input += base + "^{commit}\n" + base + "^{tree}\n";
						expected += "commit\ntree\n";
						tips += base + "\n";
					}
					const auto check = [&]() -> git_process_result<bool> {
						const auto checked = workspace_git(path, { "cat-file", "--batch-check=%(objecttype)" }, aStop, false, input);
						if (!checked) {
							return std::unexpected(checked.error());
						}
						return checked->StandardOutput == expected;
					};
					const auto checked = check();
					// A borrowed store that has gone makes Git complain on standard
					// error, or fail.
					if (!checked && (!borrowedLine || (checked.error().Code != git_process_failure::nonzero_exit && checked.error().Code != git_process_failure::malformed_output))) {
						return std::unexpected(checked.error());
					}
					if (checked && *checked) {
						return reattached;
					}
					// [[BPR-2289]]. The borrowed store no longer lends the head or
					// the base: the clone was moved, removed, or dropped them. The
					// head and the base are copied from the review's cache, the
					// workspace's history ends at them, and the alternates line
					// goes. Nothing is copied when the cache lacks them.
					if (!borrowedLine || !repair_borrowed_workspace(path, aRepository, *reattached.Workspace.PinnedHead, tips, *borrowedLine, aStop)) {
						return std::unexpected(git_process_failure::object_unavailable);
					}
					const auto repaired = check();
					if (!repaired) {
						return std::unexpected(repaired.error());
					}
					if (!*repaired) {
						return std::unexpected(git_process_failure::object_unavailable);
					}
					return reattached;
				}
				auto checked = workspace_git(path, { "rev-list", "--objects", "--no-object-names", "--missing=print", head, "HEAD" }, aStop);
				if (!checked) {
					return std::unexpected(checked.error());
				}
				const auto hashBytes = head.size();
				const auto missing   = workspace_missing_objects(checked->StandardOutput, hashBytes);
				// One move behind: the holes the stored conversation keeps are
				// the old head's; the moved head's are listed again, as the move
				// listed them.
				if (behind && aWorkspace.SparseMissingObjects) {
					auto manifest = sparse_missing_manifest(path, head, aStop);
					if (!manifest) {
						return std::unexpected(manifest.error());
					}
					reattached.SparseMissingObjects = std::move(*manifest);
				}
				const auto permitted = reattached.SparseMissingObjects
					? workspace_missing_objects(*reattached.SparseMissingObjects, hashBytes)
					: std::nullopt;
				if (!missing || !permitted || !std::includes(permitted->begin(), permitted->end(), missing->begin(), missing->end())) {
					return std::unexpected(git_process_failure::object_unavailable);
				}
				return reattached;
			}

			/// The fields of \p aText between \p aSeparator, the empty ones too.
			[[nodiscard]] static auto split_fields(const std::string_view aText, const char aSeparator) -> std::vector<std::string_view>
			{
				auto fields = std::vector<std::string_view>{ };
				auto start  = std::size_t{ 0U };
				while (start < aText.size()) {
					const auto end = std::min(aText.find(aSeparator, start), aText.size());
					fields.push_back(aText.substr(start, end - start));
					start = end + 1U;
				}
				return fields;
			}

			/// A saved branch's name: under `bpr/saved/`, and one Git accepts.
			[[nodiscard]] static auto saved_branch_name(const std::string_view aName) -> bool
			{
				return aName.starts_with("bpr/saved/") && aName.size() <= 200U && !aName.ends_with('/') && !aName.ends_with(".lock")
					&& aName.find("..") == std::string_view::npos && aName.find("//") == std::string_view::npos && aName.find("/.") == std::string_view::npos
					&& std::ranges::all_of(aName, [](const char aCharacter) {
						   return (aCharacter >= 'a' && aCharacter <= 'z') || (aCharacter >= 'A' && aCharacter <= 'Z') || (aCharacter >= '0' && aCharacter <= '9')
							   || aCharacter == '/' || aCharacter == '-' || aCharacter == '_' || aCharacter == '.';
					   });
			}

			/// \brief What lies between \p aFrom and \p aTo, bounded as the
			/// move note lists it.
			[[nodiscard]] auto workspace_move_history(const std::filesystem::path& aWorkspace, const std::string& aFrom, const std::string& aTo, const std::stop_token aStop)
				-> core::conversation_move_history
			{
				auto       history = core::conversation_move_history{ };
				const auto linear  = workspace_git(aWorkspace, { "merge-base", "--is-ancestor", aFrom, aTo }, aStop, true);
				history.Linear     = linear && linear->ExitCode == 0;
				auto listed        = linear.has_value();
				if (history.Linear) {
					const auto range = aFrom + ".." + aTo;
					const auto log   = workspace_git(aWorkspace, { "log", "--reverse", "--no-decorate", "--format=%H%x00%s", range, "--" }, aStop);
					listed           = listed && log.has_value();
					for (const auto text : log ? split_fields(log->StandardOutput, '\n') : std::vector<std::string_view>{ }) {
						const auto nul = text.find('\0');
						if (nul == std::string_view::npos) {
							continue;
						}
						if (history.Commits.size() < core::maximum_move_note_commits) {
							history.Commits.emplace_back(std::string{ text.substr(0U, 7U) }, std::string{ text.substr(nul + 1U) });
						}
						++history.CommitCount;
					}
				}
				const auto diff = workspace_git(aWorkspace, { "diff", "--name-only", "-z", "--no-renames", aFrom, aTo, "--" }, aStop);
				listed          = listed && diff.has_value();
				for (const auto name : diff ? split_fields(diff->StandardOutput, '\0') : std::vector<std::string_view>{ }) {
					if (name.empty()) {
						continue;
					}
					if (history.Files.size() < core::maximum_move_note_files) {
						history.Files.emplace_back(name.begin(), name.end());
					}
					++history.FileCount;
				}
				history.Listed = listed;
				if (!listed) {
					history.Commits.clear();
					history.CommitCount = 0U;
					history.Files.clear();
					history.FileCount = 0U;
				}
				return history;
			}

			/// \brief Step 3 of a move for a partial-history workspace: the new
			/// head's commit and what the workspace keeps of it, from the
			/// review's cache, its history ending there.
			///
			/// \details With \p aFiles (a workspace of only the pull request's
			/// files) the cache lends the head's commit and trees, the host the
			/// files' bytes, each checked against its blob, and \p aPatterns
			/// becomes the head's sparse patterns. Without them the cache lends
			/// the head's whole snapshot. Answers the head's holes.
			[[nodiscard]] auto bring_partial_head(const std::filesystem::path& aWorkspace, const std::filesystem::path& aRepository, const std::string& aHead, const std::string& aBase,
												  const std::string& aOld, const std::optional<application::git_workspace_files>& aFiles, std::string& aPatterns, const std::stop_token aStop)
				-> git_process_result<std::string>
			{
				auto held = common_git_arguments(aRepository, HooksRoot);
				append_arguments(held, "cat-file", "--batch-check=%(objecttype)");
				const auto answered = submit(process_request{ .Arguments = std::move(held), .Input = memory_input{ aHead + "\n" + aBase + "\n" }, .StandardOutputLimit = 1024U }, aStop);
				if (!answered || !answered->StandardOutput.starts_with("commit\n")) {
					return std::unexpected(git_process_failure::object_unavailable);
				}
				const auto alternate = std::pair{ std::string{ "GIT_ALTERNATE_OBJECT_DIRECTORIES" }, quoted_object_alternate(aRepository / "objects") };
				const auto pack      = path_text(aWorkspace / ".git" / "objects" / "pack" / "pack");
				if (aFiles) {
					auto rootTree = common_git_arguments(aRepository, HooksRoot);
					append_arguments(rootTree, "rev-parse", "--verify", aHead + "^{tree}");
					const auto root      = submit(process_request{ .Arguments = std::move(rootTree), .StandardOutputLimit = 128U }, aStop);
					auto       listTrees = common_git_arguments(aRepository, HooksRoot);
					append_arguments(listTrees, "ls-tree", "-r", "-d", "--format=%(objectname)", aHead);
					const auto trees = submit(process_request{ .Arguments = std::move(listTrees), .Timeout = pack_process_timeout, .StandardOutputLimit = 64U * 1024U * 1024U }, aStop);
					if (!root || !trees) {
						return std::unexpected(!root ? root.error() : trees.error());
					}
					if (const auto packed = workspace_git(aWorkspace, { "pack-objects", "--delta-base-offset", "--non-empty", "--", pack }, aStop, false, aHead + "\n" + root->StandardOutput + trees->StandardOutput, alternate);
						!packed) {
						return std::unexpected(packed.error());
					}
					auto total = std::size_t{ 0U };
					aPatterns.clear();
					for (const auto& file : *aFiles) {
						total += file.Bytes.size();
						if (total > application::maximum_pull_request_workspace_bytes || file.Path.empty() || file.Path.find('\n') != std::string::npos
							|| (file.Mode != 0100644U && file.Mode != 0100755U && file.Mode != 0120000U)) {
							return std::unexpected(git_process_failure::invalid_request);
						}
						const auto stored = workspace_git(aWorkspace, { "hash-object", "-w", "--stdin" }, aStop, false, std::string{ file.Bytes.begin(), file.Bytes.end() });
						if (!stored || stored->StandardOutput != std::string{ core::canonical_hex(file.Blob).view() } + "\n") {
							return std::unexpected(stored ? git_process_error{ git_process_failure::object_unavailable, "A pull request file does not match its blob.\n" } : stored.error());
						}
						append_sparse_pattern(aPatterns, file.Path);
					}
					if (!add_shallow_heads(aWorkspace, { aHead })) {
						return std::unexpected(git_process_failure::invalid_repository);
					}
				} else {
					// The history ends at the head, and the snapshot is copied less
					// what the old head already holds.
					if (!add_shallow_heads(aWorkspace, { aHead })) {
						return std::unexpected(git_process_failure::invalid_repository);
					}
					if (const auto packed = workspace_git(aWorkspace, { "pack-objects", "--revs", "--delta-base-offset", "--non-empty", "--", pack }, aStop, false, aHead + "\n^" + aOld + "\n", alternate);
						!packed) {
						return std::unexpected(git_process_failure::object_unavailable);
					}
				}
				const auto checked = workspace_git(aWorkspace, { "cat-file", "--batch-check=%(objecttype)" }, aStop, false, aHead + "^{commit}\n" + aHead + "^{tree}\n");
				if (!checked || checked->StandardOutput != "commit\ntree\n") {
					return std::unexpected(git_process_failure::object_unavailable);
				}
				auto holes = sparse_missing_manifest(aWorkspace, aHead, aStop);
				// A whole snapshot has none.
				if (holes && !aFiles && !holes->empty()) {
					return std::unexpected(git_process_failure::object_unavailable);
				}
				return holes;
			}

			[[nodiscard]] auto move_agent_workspace(const application::git_agent_workspace_move_request& aRequest, const std::stop_token aStop)
				-> git_process_result<application::git_agent_workspace_move_result> override
			{
				using state          = core::conversation_workspace_state;
				using reconcile      = core::conversation_reconcile;
				const auto& stored   = aRequest.Move.Workspace;
				const auto  saving   = aRequest.Move.Reconcile == reconcile::save_and_move || aRequest.Move.Reconcile == reconcile::ask_agent;
				auto        boundary = process_boundary_lock{ IsolationRoot, aStop };
				if (!boundary.valid() || !application::valid(stored) || !stored.LifetimeGuard || !WorkspaceRegistry || !stored.Workspace.PinnedHead
					|| aRequest.Move.Head.algorithm() != stored.Workspace.PinnedHead->algorithm() || aRequest.Move.Base.algorithm() != aRequest.Move.Head.algorithm()
					|| aRequest.Move.Head == *stored.Workspace.PinnedHead || (saving && !saved_branch_name(aRequest.Move.SavedBranch))) {
					return std::unexpected(git_process_failure::invalid_request);
				}
				// A partial-history workspace's history ends at its head. One that
				// holds only the pull request's files is given the new head's
				// files (`PullRequestFiles`), as materialization is.
				const auto  partial = stored.Workspace.Shallow;
				const auto& files   = aRequest.Move.PullRequestFiles;
				if (files && (!partial || stored.Workspace.BorrowsHistory || files->size() > application::maximum_pull_request_workspace_files)) {
					return std::unexpected(git_process_failure::invalid_request);
				}
				auto registryBoundary = process_boundary_lock{ *WorkspaceRegistry, aStop };
				if (!registryBoundary.valid()) {
					return std::unexpected(aStop.stop_requested() ? git_process_failure::cancelled : git_process_failure::invalid_configuration);
				}
				auto result = application::git_agent_workspace_move_result{ .Workspace = stored };

				// The record's lock, exclusive: the owner this process made holds
				// it shared and converts; any other is opened and locked here. A
				// lock another process holds is a turn running: busy.
				const auto ownersLock = std::scoped_lock{ WorkspaceOwners->Mutex };
				const auto journal    = std::filesystem::path{ stored.LifetimeGuard->Path };
				auto       found      = WorkspaceOwners->Owners.find(stored.LifetimeGuard->Path);
				auto       local      = std::optional<workspace_ownership>{ };
				auto*      owner      = static_cast<workspace_ownership*>(nullptr);
				if (found != WorkspaceOwners->Owners.end()) {
					owner = dynamic_cast<workspace_ownership*>(found->second.second.get());
					if (owner == nullptr || found->second.first.Workspace.Path != stored.Workspace.Path) {
						return std::unexpected(git_process_failure::invalid_repository);
					}
					if (!owner->exclusive()) {
						result.Observed = state::busy;
						return result;
					}
				} else {
					if (journal.parent_path() != *WorkspaceRegistry || journal.extension() != ".jsonl"
						|| !admit_workspace_object(journal, false, workspace_refusal_check::record_not_private, nullptr)) {
						return std::unexpected(git_process_failure::invalid_repository);
					}
					workspace_descriptor descriptor{ open_journal(journal) };
					if (!descriptor.valid()) {
						return std::unexpected(git_process_failure::invalid_repository);
					}
					if (!journal_lock(descriptor.get(), true)) {
						if (!lock_busy()) {
							return std::unexpected(git_process_failure::invalid_repository);
						}
						result.Observed = state::busy;
						return result;
					}
					auto record = load_workspace_record(descriptor.get(), *WorkspaceRegistry, stored.ParentDirectory.parent_path(), journal.stem().string(), true);
					if (!record || record->Phase != 7U) {
						return std::unexpected(git_process_failure::invalid_repository);
					}
					local.emplace(*WorkspaceRegistry, stored.ParentDirectory.parent_path(), std::move(*record), descriptor.release());
					owner = &*local;
				}
				// Shared again however this returns, for the owner this process made.
				class shared_again
				{
				public:
					explicit shared_again(workspace_ownership* aOwner)
						: Owner{ aOwner }
					{ }
					~shared_again()
					{
						if (Owner != nullptr) {
							static_cast<void>(Owner->shared());
						}
					}
					shared_again(const shared_again&)                    = delete;
					shared_again(shared_again&&)                         = delete;
					auto operator=(const shared_again&) -> shared_again& = delete;
					auto operator=(shared_again&&) -> shared_again&      = delete;

				private:
					workspace_ownership* Owner;
				};
				const auto restoreShared = shared_again{ local ? nullptr : owner };

				// 1. Validate as inspect does, finishing or undoing a move a crash
				// interrupted. The workspace is then at the journal's head.
				auto inspected = inspect_agent_workspace_locked(stored, aRequest.Repository, true, aStop);
				if (!inspected) {
					return std::unexpected(inspected.error());
				}
				result.Workspace = *inspected;
				const auto path  = std::filesystem::path{ stored.Workspace.Path };
				const auto known = std::string{ core::canonical_hex(*stored.Workspace.PinnedHead).view() };
				const auto old   = std::string{ core::canonical_hex(*inspected->Workspace.PinnedHead).view() };
				const auto head  = std::string{ core::canonical_hex(aRequest.Move.Head).view() };
				const auto base  = std::string{ core::canonical_hex(aRequest.Move.Base).view() };
				if (owner->Record.Head != old) {
					return std::unexpected(git_process_failure::invalid_repository);
				}
				// A partial history's moved head keeps its own holes, and the
				// workspace needs no base.
				auto       holes = std::optional<std::string>{ };
				const auto moved = [&] {
					auto workspace                 = *inspected;
					workspace.Workspace.PinnedHead = aRequest.Move.Head;
					workspace.OwnershipMarker      = workspace_marker(owner->Record, head);
					if (partial) {
						workspace.RequiredBase.reset();
						if (holes) {
							workspace.SparseMissingObjects = holes;
						}
					} else {
						workspace.RequiredBase = aRequest.Move.Base;
					}
					return workspace;
				};
				// A partial history holds neither head's ancestry: the note gives
				// the commands that show what changed.
				const auto history = [&](const std::string& aFrom) {
					return partial ? core::conversation_move_history{ .Linear = true, .Listed = false } : workspace_move_history(path, aFrom, head, aStop);
				};
				// A crash after the journal line and before the conversation was
				// stored already moved it here.
				if (old == head) {
					result.Moved     = true;
					result.Workspace = moved();
					result.History   = history(known);
					return result;
				}
				// A record past half its bound is compacted first, so moves
				// never run out of room.
				if (!owner->move_fits(head, workspace_journal_compaction_bytes) && !owner->compact() && (!owner->boundary_valid() || !owner->move_fits(head))) {
					return std::unexpected(git_process_error{ git_process_failure::invalid_repository, "the workspace's ownership record could not be compacted" });
				}

				// 2. Observe edits and agent commits. With either and no
				// reconcile, nothing changes.
				const auto status = workspace_git(path, { "status", "--porcelain=v1", "-z", "--untracked-files=all", "--ignore-submodules=none" }, aStop);
				const auto now    = workspace_git(path, { "rev-parse", "--verify", "HEAD^{commit}" }, aStop);
				if (!status || !now) {
					return std::unexpected(!status ? status.error() : now.error());
				}
				const auto current = now->StandardOutput.substr(0U, now->StandardOutput.find('\n'));
				const auto edits   = !status->StandardOutput.empty();
				const auto commits = current != old;
				result.Observed    = edits && commits ? state::edits_and_commits
					: edits                           ? state::local_edits
					: commits                         ? state::agent_commits
													  : state::clean;
				if (result.Observed != state::clean && aRequest.Move.Reconcile == reconcile::none) {
					return result;
				}
				const auto work   = result.Observed != state::clean;
				const auto rebase = work && aRequest.Move.Reconcile == reconcile::rebase;
				const auto save   = work && saving;
				// A partial-history workspace carries edits onto the new head by a
				// three-way read; commits are kept on a branch instead.
				if (partial && rebase && commits) {
					return std::unexpected(git_process_error{ git_process_failure::invalid_request, "a partial-history workspace's commits are kept on a branch, not rebased" });
				}
				if (save) {
					const auto existing = workspace_git(path, { "rev-parse", "--verify", "--quiet", "refs/heads/" + aRequest.Move.SavedBranch }, aStop, true);
					if (!existing || existing->ExitCode != 1) {
						return std::unexpected(existing ? git_process_error{ git_process_failure::invalid_request, "the saved branch already exists" } : existing.error());
					}
				}

				// 3. The new head's and base's objects, from the review's cache.
				const auto algorithm = aRequest.Move.Head.algorithm() == core::git_hash_algorithm::sha1 ? git_hash_algorithm::sha1 : git_hash_algorithm::sha256;
				if (!valid_repository(aRequest.Repository, algorithm)) {
					return std::unexpected(git_process_failure::object_unavailable);
				}
				auto patterns = std::string{ };
				if (partial) {
					auto copied = bring_partial_head(path, aRequest.Repository, head, base, old, files, patterns, aStop);
					if (!copied) {
						return std::unexpected(copied.error());
					}
					holes = std::move(*copied);
				} else {
					auto held = common_git_arguments(aRequest.Repository, HooksRoot);
					append_arguments(held, "cat-file", "--batch-check=%(objecttype)");
					const auto answered = submit(process_request{ .Arguments = std::move(held), .Input = memory_input{ head + "\n" + base + "\n" }, .StandardOutputLimit = 1024U }, aStop);
					if (!answered || answered->StandardOutput != "commit\ncommit\n") {
						return std::unexpected(git_process_failure::object_unavailable);
					}
					const auto packed  = workspace_git(path, { "pack-objects", "--revs", "--delta-base-offset", "--non-empty", "--", path_text(path / ".git" / "objects" / "pack" / "pack") }, aStop, false,
													   head + "\n" + base + "\n^" + old + "\n",
													   std::pair{ std::string{ "GIT_ALTERNATE_OBJECT_DIRECTORIES" }, quoted_object_alternate(aRequest.Repository / "objects") });
					const auto checked = workspace_git(path, { "cat-file", "--batch-check=%(objecttype)" }, aStop, false, head + "^{commit}\n" + head + "^{tree}\n" + base + "^{commit}\n" + base + "^{tree}\n");
					if (!packed || !checked || checked->StandardOutput != "commit\ntree\ncommit\ntree\n") {
						return std::unexpected(git_process_failure::object_unavailable);
					}
				}

				// 4. Keep the work: edits as a WIP commit on a detached HEAD (a
				// branch the agent made keeps pointing where it did), the
				// pre-move ref, and the saved branch.
				const auto branch = work ? workspace_git(path, { "symbolic-ref", "--quiet", "HEAD" }, aStop, true) : process_result{ process_success{ .ExitCode = 1 } };
				if (!branch) {
					return std::unexpected(branch.error());
				}
				const auto attached = branch->ExitCode == 0 ? branch->StandardOutput.substr(0U, branch->StandardOutput.find('\n')) : std::string{ };
				const auto preMove  = pre_move_ref(old);
				// Back as it was, before the journal line; true when it was.
				const auto rollBack = [&] {
					const auto refs = move_refs(path);
					return refs && undo_workspace_move(path, old, *refs, false, partial, aStop)
						&& (attached.empty() || workspace_git(path, { "symbolic-ref", "HEAD", attached }, aStop));
				};
				const auto failed = [&](git_process_error aError) -> git_process_result<application::git_agent_workspace_move_result> {
					if (!rollBack()) {
						return std::unexpected(git_process_error{ git_process_failure::invalid_repository, "the move could not be undone: " + aError.Detail });
					}
					return std::unexpected(std::move(aError));
				};
				if (work) {
					if (!workspace_git(path, { "update-ref", "--no-deref", "HEAD", current }, aStop) || !workspace_git(path, { "update-ref", move_restore_ref, current }, aStop)) {
						return failed(git_process_failure::invalid_repository);
					}
					if (edits) {
						if (const auto added = workspace_git(path, { "add", "--all", "--sparse", "--", "." }, aStop); !added) {
							return failed(added.error());
						}
						if (partial) {
							// Git's commit would verify the blobs a partial history
							// lacks: the tree is written without that check.
							const auto tree = workspace_git(path, { "write-tree", "--missing-ok" }, aStop);
							const auto wip  = tree ? workspace_git(path, { "commit-tree", tree->StandardOutput.substr(0U, tree->StandardOutput.find('\n')), "-p", current, "-m", wip_subject }, aStop) : tree;
							if (!wip) {
								return failed(wip.error());
							}
							if (!workspace_git(path, { "update-ref", "--no-deref", "HEAD", wip->StandardOutput.substr(0U, wip->StandardOutput.find('\n')) }, aStop)) {
								return failed(git_process_failure::invalid_repository);
							}
						} else if (const auto committed = workspace_git(path, { "commit", "--quiet", "--no-verify", "--no-gpg-sign", "--author=BetterPullReview <agent-workspace@betterpullreview.invalid>", "--message", wip_subject }, aStop);
								   !committed) {
							return failed(committed.error());
						}
						workspace_checkpoint("move-after-wip");
					}
					if (!workspace_git(path, { "update-ref", preMove, "HEAD" }, aStop)
						|| (save && !workspace_git(path, { "update-ref", "refs/heads/" + aRequest.Move.SavedBranch, "HEAD", std::string(old.size(), '0') }, aStop))) {
						return failed(git_process_failure::invalid_repository);
					}
				}

				// 5. The in-progress record, then 6. the checkout or the rebase.
				if (!workspace_git(path, { "update-ref", move_target_ref, head }, aStop)) {
					return failed(git_process_failure::invalid_repository);
				}
				workspace_checkpoint("move-after-target");
				// The new head's patterns, the old ones kept until the move ends.
				// Edits carried onto the new head stay in view with it.
				if (files && rebase) {
					const auto changed = workspace_git(path, { "diff-tree", "-r", "--name-only", "-z", "--no-renames", old, "HEAD" }, aStop);
					if (!changed) {
						return failed(changed.error());
					}
					for (const auto name : split_fields(changed->StandardOutput, '\0')) {
						if (!name.empty()) {
							append_sparse_pattern(patterns, name);
						}
					}
				}
				if (files) {
					const auto      info = path / ".git" / "info";
					std::error_code copyError;
					if (!private_regular_file(info / "sparse-checkout")
						|| !std::filesystem::copy_file(info / "sparse-checkout", path / ".git" / sparse_backup_name, std::filesystem::copy_options::overwrite_existing, copyError)
						|| copyError || !sync_workspace_directory(path / ".git") || !write_private_file(info / "sparse-checkout", patterns)) {
						return failed(git_process_failure::invalid_repository);
					}
					workspace_checkpoint("move-after-patterns");
				}
				if (partial) {
					// Two- and three-way reads in place of checkout and rebase;
					// Git notes the absent blobs on standard error and its exit
					// status decides. A read merges only from an index whose
					// stat data is current, as checkout makes it first.
					if (const auto refreshed = workspace_git(path, { "update-index", "-q", "--refresh" }, aStop, true, { }, std::nullopt, true); !refreshed) {
						return failed(refreshed.error());
					}
					if (rebase) {
						const auto merged = workspace_git(path, { "read-tree", "-m", "-u", old, "HEAD", head }, aStop, false, { }, std::nullopt, true);
						if (!merged) {
							return failed(merged.error());
						}
						const auto unmerged  = workspace_git(path, { "ls-files", "--unmerged", "-z" }, aStop);
						auto       conflicts = std::vector<std::string>{ };
						for (const auto entry : unmerged ? split_fields(unmerged->StandardOutput, '\0') : std::vector<std::string_view>{ }) {
							const auto tab = entry.find('\t');
							if (tab != std::string_view::npos && std::ranges::find(conflicts, entry.substr(tab + 1U)) == conflicts.end()) {
								conflicts.emplace_back(entry.substr(tab + 1U));
							}
						}
						if (!unmerged) {
							return failed(unmerged.error());
						}
						if (!conflicts.empty()) {
							if (!rollBack()) {
								return std::unexpected(git_process_error{ git_process_failure::invalid_repository, "the rebase conflicted and could not be undone" });
							}
							result.History.Conflicts = std::move(conflicts);
							return result;
						}
						// The merged edits stay in the tree, uncommitted.
						if (!workspace_git(path, { "reset", "--quiet", "--mixed", head }, aStop, false, { }, std::nullopt, true)) {
							return failed(git_process_failure::invalid_repository);
						}
					} else if (const auto read = workspace_git(path, { "read-tree", "-m", "-u", "HEAD", head }, aStop, false, { }, std::nullopt, true); !read) {
						return failed(read.error());
					}
					if (!workspace_git(path, { "update-ref", "--no-deref", "HEAD", head }, aStop)) {
						return failed(git_process_failure::invalid_repository);
					}
				} else if (rebase) {
					const auto rebased = workspace_git(path, { "-c", "rebase.updateRefs=false", "rebase", "--quiet", "--no-autosquash", "--no-autostash", "--no-gpg-sign", "--onto", head, old }, aStop);
					if (!rebased) {
						const auto unmerged  = workspace_git(path, { "diff", "--name-only", "-z", "--diff-filter=U" }, aStop);
						auto       conflicts = std::vector<std::string>{ };
						for (const auto name : unmerged ? split_fields(unmerged->StandardOutput, '\0') : std::vector<std::string_view>{ }) {
							if (!name.empty()) {
								conflicts.emplace_back(name.begin(), name.end());
							}
						}
						if (conflicts.empty()) {
							return failed(rebased.error());
						}
						if (!rollBack()) {
							return std::unexpected(git_process_error{ git_process_failure::invalid_repository, "the rebase conflicted and could not be undone" });
						}
						result.History.Conflicts = std::move(conflicts);
						return result;
					}
					// The WIP commit, rebased, becomes uncommitted edits again.
					const auto tip = workspace_git(path, { "log", "-1", "--format=%an%x00%s", "HEAD" }, aStop);
					if (edits && tip && tip->StandardOutput == std::string{ wip_identity } + '\0' + std::string{ wip_subject } + "\n"
						&& !workspace_git(path, { "reset", "--quiet", "--mixed", "HEAD~1" }, aStop)) {
						return failed(git_process_failure::invalid_repository);
					}
				} else if (const auto checkedOut = workspace_git(path, { "checkout", "--quiet", "--detach", head }, aStop); !checkedOut) {
					return failed(checkedOut.error());
				}
				workspace_checkpoint("move-after-checkout");

				// 7. The journal line, the marker, and the in-progress refs go.
				// The line comes first, so the marker always names the record's
				// head or the head it moved from.
				if (!owner->append_move(head)) {
					return failed(git_process_failure::invalid_repository);
				}
				workspace_checkpoint("move-after-journal");
				if (!write_workspace_marker(path, workspace_marker(owner->Record, head))) {
					return std::unexpected(git_process_failure::invalid_repository);
				}
				workspace_checkpoint("move-after-marker");
				if (!drop_sparse_backup(path) || (work && !workspace_git(path, { "update-ref", "-d", move_restore_ref }, aStop))
					|| !workspace_git(path, { "update-ref", "-d", move_target_ref }, aStop)) {
					return std::unexpected(git_process_failure::invalid_repository);
				}

				// 8. The reattached workspace, and what lies between.
				result.Moved     = true;
				result.Workspace = moved();
				if (found != WorkspaceOwners->Owners.end()) {
					found->second.first = result.Workspace;
				}
				result.History         = history(known);
				result.History.Rebased = rebase;
				if (save) {
					result.History.SavedBranch = aRequest.Move.SavedBranch;
				}
				if (work) {
					result.History.PreMoveRef = preMove;
				}
				return result;
			}

			[[nodiscard]] auto cleanup_agent_workspace(
				const application::owned_agent_workspace& aWorkspace,
				const std::stop_token                     aStop)
				-> git_process_result<void> override
			{
				if (aStop.stop_requested()) {
					return std::unexpected{ git_process_failure::cancelled };
				}
				auto boundary = process_boundary_lock{ IsolationRoot, aStop };
				if (!boundary.valid()) {
					return std::unexpected{
						aStop.stop_requested()
							? git_process_failure::cancelled
							: git_process_failure::invalid_configuration
					};
				}
				if (WorkspaceRegistry) {
					if (!aWorkspace.LifetimeGuard) {
						return std::unexpected{ git_process_failure::invalid_request };
					}
					// [[BPR-2181]]. Found whichever of the profile's cache
					// sessions made it.
					const auto lock  = std::scoped_lock{ WorkspaceOwners->Mutex };
					const auto found = WorkspaceOwners->Owners.find(aWorkspace.LifetimeGuard->Path);
					if (found == WorkspaceOwners->Owners.end() || found->second.first != aWorkspace) {
						return std::unexpected{ git_process_failure::invalid_request };
					}
					if (!found->second.second->cleanup()) {
						return std::unexpected{ git_process_failure::invalid_repository };
					}
					WorkspaceOwners->Owners.erase(found);
					return { };
				}
				if (aWorkspace.LifetimeGuard) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				const auto isolation   = canonical_existing(IsolationRoot);
				const auto parent      = canonical_existing(aWorkspace.ParentDirectory);
				const auto destination = resolve_canonical_existing(
					std::filesystem::path{ aWorkspace.Workspace.Path });
				if (
					!application::valid(aWorkspace) || !isolation.has_value()
					|| !parent.has_value() || !destination.has_value()
					|| !private_directory(*parent) || !private_directory(*destination)
					|| destination->parent_path() != *parent
					|| path_begins_with(*parent, *isolation)
					|| path_begins_with(*isolation, *parent)
					|| !read_exact_file(
						*destination / ".git" / "bpr-owned-workspace",
						aWorkspace.OwnershipMarker)) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				const auto identity = exact_directory_identity(
					aWorkspace.DirectoryIdentity);
				if (!identity.has_value()) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				auto ownedPath = *destination;
				if (!quarantine_and_remove_exact(ownedPath, *identity, true)) {
					return std::unexpected{ git_process_failure::invalid_repository };
				}
				return { };
			}

			[[nodiscard]] auto materialize_blob(
				const application::git_blob_request&        aRequest,
				application::git_blob_materialization_sink& aSink,
				const std::stop_token                       aStop)
				-> git_process_result<void> override
			{
				if (
					!application::valid(aRequest.Blob)
					|| aRequest.MaximumBytes == 0U
					|| aRequest.MaximumBytes
						> application::maximum_git_blob_materialization_bytes) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				if (!valid_repository(aRequest.Repository, aRequest.Blob.Algorithm)) {
					return std::unexpected{ git_process_failure::invalid_repository };
				}

				const auto blob      = object_text(aRequest.Blob);
				auto       arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(
					arguments,
					"cat-file",
					"--batch-check=%(objectname) %(objecttype) %(objectsize)");
				const auto checked = submit(
					process_request{
						.Arguments = std::move(arguments),
						.Input     = memory_input{ blob + "\n" },
					},
					aStop);
				if (!checked.has_value()) {
					return std::unexpected{ checked.error() };
				}
				const auto parsedSize = detail::parse_blob_size(checked->StandardOutput, blob, aRequest.MaximumBytes);
				if (!parsedSize.has_value()) {
					return std::unexpected{ parsedSize.error() };
				}
				const auto size = *parsedSize;

				arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(arguments, "cat-file", "blob", blob);
				const auto content = submit(
					process_request{
						.Arguments           = std::move(arguments),
						.StandardOutputLimit = static_cast<std::size_t>(size),
					},
					aStop);
				if (!content.has_value()) {
					return std::unexpected{ content.error() };
				}
				if (content->StandardOutput.size() != static_cast<std::size_t>(size)) {
					return std::unexpected{ git_process_failure::malformed_output };
				}
				aSink.accept(
					aRequest.Blob,
					std::as_bytes(std::span{ content->StandardOutput }));
				return { };
			}

			[[nodiscard]] auto find_blob_at_path(
				const application::git_tree_entry_request& aRequest,
				const std::stop_token                      aStop)
				-> git_process_result<std::optional<application::git_blob_id>> override
			{
				if (!application::valid(aRequest.Commit)
					|| !valid_tree_entry_path(aRequest.Path)) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				if (!valid_repository(aRequest.Repository, aRequest.Commit.Algorithm)) {
					return std::unexpected{ git_process_failure::invalid_repository };
				}

				const auto requestedPath = tree_entry_path_text(aRequest.Path);
				auto       arguments     = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(
					arguments,
					"ls-tree",
					"-z",
					"--full-tree",
					object_text(aRequest.Commit),
					"--",
					":(literal)" + requestedPath);
				const auto listed = submit(
					process_request{
						.Arguments = std::move(arguments),
						.StandardOutputLimit
						= application::maximum_git_tree_entry_path_bytes + 128U,
					},
					aStop);
				if (!listed.has_value()) {
					return std::unexpected{ listed.error() };
				}
				return detail::parse_ls_tree_blob(listed->StandardOutput, requestedPath, aRequest.Commit.Algorithm);
			}

			[[nodiscard]] auto changed_entries(const application::git_changed_entries_request& aRequest, application::git_changed_entry_sink& aSink, const std::stop_token aStop)
				-> git_process_result<void> override
			{
				if (!application::valid(aRequest.Left) || !application::valid(aRequest.Right) || aRequest.Left.Algorithm != aRequest.Right.Algorithm) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				if (!valid_repository(aRequest.Repository, aRequest.Left.Algorithm)) {
					return std::unexpected{ git_process_failure::invalid_repository };
				}
				auto arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(arguments, "diff-tree", "-r", "-z", "--raw", "--no-abbrev", "--no-commit-id", "--no-ext-diff", "--no-textconv", "--find-renames=100%", "--find-copies=100%", "-l10000", object_text(aRequest.Left), object_text(aRequest.Right), "--");
				const auto listed = submit(process_request{ .Arguments = std::move(arguments), .StandardOutputLimit = application::maximum_git_changed_catalogue_bytes }, aStop);
				if (!listed) {
					return std::unexpected{ listed.error() };
				}
				const auto parsed = detail::parse_changed_entries(listed->StandardOutput, aRequest.Left.Algorithm);
				if (!parsed) {
					return std::unexpected{ parsed.error() };
				}
				for (const auto& entry : *parsed) {
					if (aStop.stop_requested()) {
						return std::unexpected{ git_process_failure::cancelled };
					}
					if (!aSink.accept(entry)) {
						return std::unexpected{ git_process_failure::standard_output_limit };
					}
				}
				return { };
			}

			[[nodiscard]] auto find_rename_pairs(
				const application::git_rename_pair_request& aRequest,
				const std::stop_token                       aStop)
				-> git_process_result<application::git_rename_pair_observation> override
			{
				const auto algorithm = aRequest.Left.Algorithm;
				if (!application::valid(aRequest.Left)
					|| !application::valid(aRequest.Right)
					|| aRequest.Right.Algorithm != algorithm
					|| !valid_tree_entry_path(aRequest.CurrentPath)
					|| (aRequest.PreviousPath.has_value()
						&& !valid_tree_entry_path(*aRequest.PreviousPath))) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				if (!valid_repository(aRequest.Repository, algorithm)) {
					return std::unexpected{ git_process_failure::invalid_repository };
				}

				const auto currentPath  = tree_entry_path_text(aRequest.CurrentPath);
				const auto previousPath = aRequest.PreviousPath.has_value()
					? std::optional{ tree_entry_path_text(*aRequest.PreviousPath) }
					: std::nullopt;
				auto       arguments    = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(
					arguments,
					"diff-tree",
					"-r",
					"-z",
					"--no-commit-id",
					"--name-status",
					"--diff-filter=R",
					"--find-renames=50%",
					object_text(aRequest.Left),
					object_text(aRequest.Right));
				constexpr auto recordLimit
					= application::maximum_git_tree_entry_path_bytes * 2U + 8U;
				const auto renamed = submit(
					process_request{
						.Arguments = std::move(arguments),
						.StandardOutputLimit
						= application::maximum_git_rename_scan_records * recordLimit,
					},
					aStop);
				if (!renamed.has_value()) {
					return std::unexpected{ renamed.error() };
				}

				return detail::parse_rename_pairs(
					renamed->StandardOutput,
					currentPath,
					previousPath.has_value() ? std::optional<std::string_view>{ *previousPath } : std::nullopt);
			}

			[[nodiscard]] auto is_ancestor(
				const application::git_ancestry_request& aRequest,
				const std::stop_token                    aStop)
				-> git_process_result<git_ancestry> override
			{
				if (
					!application::valid(aRequest.Ancestor)
					|| !application::valid(aRequest.Descendant)
					|| aRequest.Ancestor.Algorithm
						!= aRequest.Descendant.Algorithm) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				if (
					!valid_repository(
						aRequest.Repository,
						aRequest.Ancestor.Algorithm)) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				const auto ancestor = inspect_commit(
					application::git_commit_request{
						.Repository = aRequest.Repository,
						.Commit     = aRequest.Ancestor,
					},
					aStop);
				if (!ancestor.has_value()) {
					return std::unexpected{ ancestor.error() };
				}
				auto arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(
					arguments,
					"merge-base",
					"--is-ancestor",
					object_text(aRequest.Ancestor),
					object_text(aRequest.Descendant));
				const auto result = submit(
					process_request{
						.Arguments    = std::move(arguments),
						.AllowExitOne = true,
					},
					aStop);
				if (!result.has_value()) {
					return std::unexpected{ result.error() };
				}
				if (!result->StandardOutput.empty()) {
					return std::unexpected{
						git_process_failure::malformed_output
					};
				}
				return result->ExitCode == 0
					? git_ancestry::ancestor
					: git_ancestry::not_ancestor;
			}

			[[nodiscard]] auto derive_comparison_base(
				const application::git_comparison_base_request& aRequest,
				const std::stop_token                           aStop)
				-> git_process_result<application::git_comparison_base_observation> override
			{
				if (!application::valid(aRequest.Head) || !application::valid(aRequest.SelectedBase)
					|| aRequest.Head.Algorithm != aRequest.SelectedBase.Algorithm) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				const auto unavailable = [](const git_process_error& aError)
					-> git_process_result<application::git_comparison_base_observation> {
					if (aError == git_process_failure::object_unavailable || aError == git_process_failure::nonzero_exit) {
						return application::git_comparison_base_observation{
							.Status = application::git_comparison_base_status::objects_unavailable,
						};
					}
					return std::unexpected{ aError };
				};
				const auto head = inspect_commit({ .Repository = aRequest.Repository, .Commit = aRequest.Head }, aStop);
				if (!head) {
					return unavailable(head.error());
				}
				const auto base = inspect_commit({ .Repository = aRequest.Repository, .Commit = aRequest.SelectedBase }, aStop);
				if (!base) {
					return unavailable(base.error());
				}
				// A merge-base walk may stop before a missing ancestor is visited.
				// Verify the full retained closure before claiming a unique result.
				const auto connected = verify_connectivity(
					{ .Repository = aRequest.Repository, .Base = aRequest.SelectedBase, .Head = aRequest.Head }, aStop);
				if (!connected) {
					return unavailable(connected.error());
				}
				auto arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(arguments, "merge-base", "--all", object_text(aRequest.Head), object_text(aRequest.SelectedBase));
				const auto result = submit(
					process_request{ .Arguments = std::move(arguments), .AllowExitOne = true }, aStop);
				if (!result) {
					return std::unexpected{ result.error() };
				}
				return parse_comparison_bases(*result, aRequest.Head.Algorithm);
			}

			/// [[BPR-2328]]. See `git_process_port::check_merge`. The merge's
			/// own objects (its trees and conflict-marked blobs) go to a fresh
			/// private directory named by `GIT_OBJECT_DIRECTORY`; the
			/// repository's objects are read through
			/// `GIT_ALTERNATE_OBJECT_DIRECTORIES` and nothing is written there.
			[[nodiscard]] auto check_merge(
				const application::git_merge_check_request& aRequest,
				const std::stop_token                       aStop)
				-> git_process_result<core::merge_check_result> override
			{
				if (!application::valid(aRequest.Base) || !application::valid(aRequest.Head)
					|| aRequest.Base.Algorithm != aRequest.Head.Algorithm) {
					return std::unexpected{ git_process_failure::invalid_request };
				}
				if (Installation.VersionMajor < 2U || (Installation.VersionMajor == 2U && Installation.VersionMinor < 38U)) {
					return std::unexpected{ git_process_failure::unsupported_git };
				}
				// Both sides' whole history, or no merge: a sparse review's
				// cache has trees and no blobs, and a merge base walk could stop
				// short of a missing ancestor.
				const auto connected = verify_connectivity(
					{ .Repository = aRequest.Repository, .Base = aRequest.Base, .Head = aRequest.Head }, aStop);
				if (!connected) {
					return std::unexpected{ connected.error() == git_process_failure::nonzero_exit ? git_process_error{ git_process_failure::object_unavailable }
																								   : connected.error() };
				}
				const auto checks = IsolationRoot / "merge-checks";
				if (!make_private_directory(checks)) {
					return std::unexpected{ git_process_failure::invalid_configuration };
				}
				auto objects = std::filesystem::path{ };
				try {
					std::random_device random;
					for (std::size_t attempt = 0U; attempt < 8U && objects.empty(); ++attempt) {
						auto nonce = std::array<std::uint8_t, 16U>{ };
						for (auto& byte : nonce) {
							byte = static_cast<std::uint8_t>(random());
						}
						const auto candidate = checks / lower_hex(nonce);
						auto       present   = std::error_code{ };
						if (!std::filesystem::exists(candidate, present) && !present && make_private_directory(candidate)) {
							objects = candidate;
						}
					}
				} catch (...) {
					objects.clear();
				}
				if (objects.empty()) {
					return std::unexpected{ git_process_failure::invalid_configuration };
				}
				const auto removeObjects = [&objects] {
					auto ignored = std::error_code{ };
					static_cast<void>(std::filesystem::remove_all(objects, ignored));
				};
				auto arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(arguments, "merge-tree", "--write-tree", "--name-only", "--no-messages", "-z",
								 object_text(aRequest.Base), object_text(aRequest.Head));
				auto result = process_result{ std::unexpected{ git_process_failure::process_start } };
				try {
					result = submit(
						process_request{
							.Arguments           = std::move(arguments),
							.StandardOutputLimit = core::maximum_merge_check_output_bytes,
							.AllowExitOne        = true,
							.Environment         = {
								{ "GIT_OBJECT_DIRECTORY", path_text(objects) },
								{ "GIT_ALTERNATE_OBJECT_DIRECTORIES", quoted_object_alternate(aRequest.Repository / "objects") },
							},
						},
						aStop);
				} catch (...) {
					removeObjects();
					throw;
				}
				removeObjects();
				if (!result) {
					return std::unexpected{ result.error() };
				}
				const auto parsed = core::parse_merge_check_output(
					result->StandardOutput,
					aRequest.Head.Algorithm == git_hash_algorithm::sha1 ? core::git_hash_algorithm::sha1 : core::git_hash_algorithm::sha256,
					result->ExitCode == 1);
				if (!parsed) {
					return std::unexpected{ git_process_failure::malformed_output };
				}
				return *parsed;
			}

			[[nodiscard]] auto read_committer_time_seconds(
				const application::git_commit_request& aRequest,
				const std::stop_token                  aStop)
				-> git_process_result<std::optional<std::int64_t>> override
			{
				const auto inspected = inspect_commit(aRequest, aStop);
				if (!inspected) {
					if (inspected.error() == git_process_failure::object_unavailable) {
						return std::nullopt;
					}
					return std::unexpected{ inspected.error() };
				}
				// [[BPR-1340]]. `log --no-walk` reads the one commit and nothing
				// it names. `show --no-patch` still diffs the commit against its
				// parent, and a sparse acquisition stores each wanted head without
				// its ancestors, so on most pull requests the read failed and every
				// locally observed update said "Date unavailable".
				auto arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(arguments, "log", "--no-walk", "--format=%ct", "--no-notes", "--no-show-signature", object_text(aRequest.Commit), "--");
				const auto result = submit(
					process_request{ .Arguments = std::move(arguments), .StandardOutputLimit = 32U }, aStop);
				if (!result) {
					return std::unexpected{ result.error() };
				}
				const auto seconds = detail::parse_committer_seconds(result->StandardOutput);
				if (!seconds.has_value()) {
					return std::unexpected{ seconds.error() };
				}
				return *seconds;
			}

			[[nodiscard]] auto verify_connectivity(
				const application::git_connectivity_request& aRequest,
				const std::stop_token                        aStop)
				-> git_process_result<void> override
			{
				if (
					!application::valid(aRequest.Base)
					|| !application::valid(aRequest.Head)
					|| aRequest.Base.Algorithm != aRequest.Head.Algorithm) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				if (
					!valid_repository(
						aRequest.Repository,
						aRequest.Base.Algorithm)) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				auto arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(
					arguments,
					"fsck",
					"--connectivity-only",
					"--no-dangling",
					"--no-reflogs",
					"--no-progress",
					"--no-name-objects",
					"--",
					object_text(aRequest.Base),
					object_text(aRequest.Head));
				const auto result = submit(
					process_request{
						.Arguments             = std::move(arguments),
						.SummarizeFailedOutput = summarize_connectivity_output,
					},
					aStop);
				if (!result.has_value()) {
					return std::unexpected{ result.error() };
				}
				if (!result->StandardOutput.empty()) {
					return std::unexpected{
						git_process_failure::malformed_output
					};
				}
				return { };
			}

			[[nodiscard]] auto update_refs(
				const application::git_update_refs_request& aRequest,
				const std::stop_token                       aStop)
				-> git_process_result<void> override
			{
				const auto algorithm = mutation_algorithm(aRequest.Mutations);
				if (
					!algorithm.has_value()
					|| aRequest.Mutations.empty()
					|| aRequest.Mutations.size()
						> application::maximum_git_ref_transaction_updates) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				if (!valid_repository(aRequest.Repository, *algorithm)) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				auto input = std::string{ "start" };
				input.push_back('\0');
				for (const auto& mutation : aRequest.Mutations) {
					const auto appended = std::visit(
						[&](const auto& aValue) {
							const auto ref = ref_text(aValue.Ref);
							if (!ref.has_value()) {
								return false;
							}
							using value_type = std::decay_t<decltype(aValue)>;
							if constexpr (
								std::is_same_v<
									value_type,
									application::git_ref_write>) {
								if (
									!application::valid(aValue.DesiredObject)
									|| aValue.DesiredObject.Algorithm
										!= *algorithm) {
									return false;
								}
								if (
									std::holds_alternative<
										application::git_ref_expected_absent>(
										aValue.ExpectedOld)) {
									input += "create " + *ref;
									input.push_back('\0');
									input += object_text(aValue.DesiredObject);
									input.push_back('\0');
									return true;
								}
								const auto expected = std::get<
														  application::git_ref_expected_object>(
														  aValue.ExpectedOld)
														  .Object;
								if (
									!application::valid(expected)
									|| expected.Algorithm != *algorithm) {
									return false;
								}
								input += "update " + *ref;
								input.push_back('\0');
								input += object_text(aValue.DesiredObject);
								input.push_back('\0');
								input += object_text(expected);
								input.push_back('\0');
								return true;
							} else {
								if (
									!application::valid(aValue.ExpectedOld)
									|| aValue.ExpectedOld.Algorithm
										!= *algorithm) {
									return false;
								}
								input += "delete " + *ref;
								input.push_back('\0');
								input += object_text(aValue.ExpectedOld);
								input.push_back('\0');
								return true;
							}
						},
						mutation);
					if (!appended) {
						return std::unexpected{
							git_process_failure::invalid_request
						};
					}
				}
				input += "prepare";
				input.push_back('\0');
				input += "commit";
				input.push_back('\0');

				auto arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(
					arguments,
					"update-ref",
					"--stdin",
					"-z",
					"--no-deref");
				const auto result = submit(
					process_request{
						.Arguments = std::move(arguments),
						.Input     = memory_input{ .Bytes = std::move(input) },
					},
					aStop);
				if (!result.has_value()) {
					return std::unexpected{ result.error() };
				}
				if (result->StandardOutput != transaction_success) {
					return std::unexpected{
						git_process_failure::malformed_output
					};
				}
				return { };
			}

			[[nodiscard]] auto inspect_ref(
				const application::git_inspect_ref_request& aRequest,
				const std::stop_token                       aStop)
				-> git_process_result<std::optional<git_commit_id>> override
			{
				const auto target = inspect_ref_target(aRequest, aStop);
				if (!target.has_value() || !target->has_value()) {
					return target;
				}
				const auto inspection = inspect_commit(
					application::git_commit_request{
						.Repository = aRequest.Repository,
						.Commit     = **target,
					},
					aStop);
				if (!inspection.has_value()) {
					return std::unexpected{ inspection.error() };
				}
				return target;
			}

			[[nodiscard]] auto inspect_ref_target(
				const application::git_inspect_ref_request& aRequest,
				const std::stop_token                       aStop)
				-> git_process_result<std::optional<git_commit_id>> override
			{
				const auto ref = ref_text(aRequest.Ref);
				if (!ref.has_value()) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				const auto algorithm = repository_algorithm(aRequest.Repository);
				if (!algorithm.has_value()) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				auto arguments = common_git_arguments(aRequest.Repository, HooksRoot);
				append_arguments(
					arguments,
					"for-each-ref",
					"--format=%(refname)%00%(objectname)%00%(symref)",
					"--count=2",
					*ref);
				const auto result = submit(
					process_request{ .Arguments = std::move(arguments) },
					aStop);
				if (!result.has_value()) {
					return std::unexpected{ result.error() };
				}
				return detail::parse_ref_record(result->StandardOutput, *ref, *algorithm);
			}

			[[nodiscard]] auto capability_probe(std::stop_token aStop)
				-> git_process_result<void>;

		private:
			[[nodiscard]] auto initialize_owned_bare_repository(
				const application::git_initialize_repository_request& aRequest,
				const std::stop_token                                 aStop)
				-> git_process_result<exact_artifact_identity>
			{
				if (
					!valid_hash_algorithm(aRequest.Algorithm)
					|| !valid_new_repository_path(aRequest.Repository)) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				std::error_code createError;
#if defined(Q_OS_UNIX)
				const auto created = ::mkdir(aRequest.Repository.c_str(), S_IRWXU) == 0;
				if (!created) {
					createError = std::error_code{ errno, std::generic_category() };
				}
#else
				const auto created = std::filesystem::create_directory(
					aRequest.Repository,
					createError);
#endif
				if (!created || createError) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				const auto identity = exact_identity(
					aRequest.Repository,
					exact_artifact_kind::directory);
				if (
					!identity.has_value()
					|| !private_directory(aRequest.Repository)) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				auto       ownedPath = aRequest.Repository;
				const auto cleanupRepository =
					[&]() noexcept {
						return quarantine_and_remove_exact(
							ownedPath,
							*identity,
							true);
					};
				auto arguments = std::vector<std::string>{
					"init",
					"--bare",
					"--quiet",
					"--initial-branch=main",
					aRequest.Algorithm == git_hash_algorithm::sha1
						? "--object-format=sha1"
						: "--object-format=sha256",
					"--template=" + path_text(TemplatesRoot),
					path_text(aRequest.Repository),
				};
				const auto result = submit(
					process_request{
						.Arguments = std::move(arguments),
						.Input     = memory_input{ },
						.Timeout   = process_timeout,
					},
					aStop);
				if (!result.has_value()) {
					if (
						result.error()
							!= git_process_failure::reap_failure
						&& !cleanupRepository()) {
						return std::unexpected{
							git_process_failure::invalid_repository
						};
					}
					return std::unexpected{ result.error() };
				}
				if (!result->StandardOutput.empty()) {
					if (!cleanupRepository()) {
						return std::unexpected{
							git_process_failure::invalid_repository
						};
					}
					return std::unexpected{
						git_process_failure::malformed_output
					};
				}
				if (
					exact_identity(
						aRequest.Repository,
						exact_artifact_kind::directory)
					!= identity) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				std::error_code permissionError;
				std::filesystem::permissions(
					aRequest.Repository,
					std::filesystem::perms::owner_all,
					std::filesystem::perm_options::replace,
					permissionError);
				const auto config = repository_config(aRequest.Algorithm);
				if (
					permissionError
					|| !write_private_file(
						aRequest.Repository / "config",
						config)
					|| !write_private_file(
						aRequest.Repository / "HEAD",
						"ref: refs/heads/main\n")
					|| exact_identity(
						   aRequest.Repository,
						   exact_artifact_kind::directory)
						!= identity
					|| !valid_repository(
						aRequest.Repository,
						aRequest.Algorithm)) {
					static_cast<void>(cleanupRepository());
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				return *identity;
			}

			[[nodiscard]] auto submit(
				process_request       aRequest,
				const std::stop_token aStop) -> process_result
			{
				if (
					!empty_private_directory(TemplatesRoot)
					|| !empty_private_directory(HooksRoot)) {
					return std::unexpected{
						git_process_failure::invalid_configuration
					};
				}
				return Worker->submit(std::move(aRequest), aStop);
			}

			[[nodiscard]] auto valid_new_repository_path(
				const std::filesystem::path& aRepository) const -> bool
			{
				if (
					aRepository.empty() || !aRepository.is_absolute()
					|| aRepository.parent_path() != RepositoriesRoot) {
					return false;
				}
				const auto name = aRepository.filename().string();
				if (
					name.size() != 68U
					|| name.substr(name.size() - 4U) != ".git"
					|| !valid_fixed_hex(name.substr(0U, 64U), 64U)) {
					return false;
				}
				std::error_code error;
				return !std::filesystem::exists(aRepository, error) && !error
					&& private_directory(RepositoriesRoot);
			}

			[[nodiscard]] auto repository_algorithm(
				const std::filesystem::path& aRepository) const
				-> std::optional<git_hash_algorithm>
			{
				if (valid_repository(aRepository, git_hash_algorithm::sha1)) {
					return git_hash_algorithm::sha1;
				}
				if (valid_repository(aRepository, git_hash_algorithm::sha256)) {
					return git_hash_algorithm::sha256;
				}
				return std::nullopt;
			}

			[[nodiscard]] auto valid_repository(
				const std::filesystem::path& aRepository,
				const git_hash_algorithm     aAlgorithm) const -> bool
			{
				if (
					!valid_hash_algorithm(aAlgorithm)
					|| aRepository.parent_path() != RepositoriesRoot) {
					return false;
				}
				const auto canonical = canonical_existing(aRepository);
				if (!canonical.has_value() || !private_directory(*canonical)) {
					return false;
				}
				const auto name = aRepository.filename().string();
				if (
					name.size() != 68U
					|| name.substr(name.size() - 4U) != ".git"
					|| !valid_fixed_hex(name.substr(0U, 64U), 64U)) {
					return false;
				}
				std::error_code error;
				if (
					!private_directory(aRepository / "objects")
					|| !private_directory(aRepository / "refs")
					|| !read_exact_file(
						aRepository / "config",
						repository_config(aAlgorithm))
					|| !read_exact_file(
						aRepository / "HEAD",
						"ref: refs/heads/main\n")
					|| std::filesystem::exists(
						aRepository / "objects" / "info" / "alternates",
						error)
					|| error
					|| std::filesystem::exists(
						aRepository
							/ "objects" / "info" / "http-alternates",
						error)
					|| error
					|| std::filesystem::exists(
						aRepository / "info" / "grafts",
						error)
					|| error
					|| std::filesystem::exists(
						aRepository / "refs" / "replace",
						error)
					|| error
					|| std::filesystem::exists(
						aRepository / "shallow",
						error)
					|| error
					|| std::filesystem::exists(
						aRepository / "worktrees",
						error)
					|| error) {
					return false;
				}
				return true;
			}

			[[nodiscard]] static auto mutation_algorithm(
				const std::span<const application::git_ref_mutation> aMutations)
				-> std::optional<git_hash_algorithm>
			{
				if (aMutations.empty()) {
					return std::nullopt;
				}
				return std::visit(
					[](const auto& aMutation)
						-> std::optional<git_hash_algorithm> {
						using mutation_type = std::decay_t<decltype(aMutation)>;
						if constexpr (
							std::is_same_v<
								mutation_type,
								application::git_ref_write>) {
							return aMutation.DesiredObject.Algorithm;
						} else {
							return aMutation.ExpectedOld.Algorithm;
						}
					},
					aMutations.front());
			}

			application::git_installation               Installation;
			std::filesystem::path                       IsolationRoot;
			std::filesystem::path                       RepositoriesRoot;
			std::filesystem::path                       IncomingRoot;
			std::filesystem::path                       TemplatesRoot;
			std::filesystem::path                       HooksRoot;
			std::unique_ptr<process_worker>             Worker;
			std::optional<std::filesystem::path>        WorkspaceRegistry;
			std::shared_ptr<installed_workspace_owners> WorkspaceOwners;
		};

		inline constexpr std::array<std::uint8_t, 230U> probe_pack{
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

		inline constexpr std::array<std::uint8_t, 271U> probe_pack_sha256{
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
			0x9f,
			0x0c,
			0x78,
			0x9c,
			0x95,
			0xcb,
			0x41,
			0x0a,
			0xc2,
			0x30,
			0x10,
			0x40,
			0xd1,
			0x7d,
			0x4e,
			0x31,
			0x7b,
			0x41,
			0x92,
			0x36,
			0x0d,
			0x13,
			0x10,
			0x29,
			0x6e,
			0xdc,
			0x8a,
			0x37,
			0x98,
			0x24,
			0x33,
			0x18,
			0x48,
			0xdb,
			0x10,
			0xa3,
			0xe8,
			0xed,
			0xd5,
			0x23,
			0xf8,
			0xd7,
			0xef,
			0xf7,
			0xc6,
			0x0c,
			0xc9,
			0x04,
			0x43,
			0xe8,
			0xc8,
			0x85,
			0xc9,
			0xe0,
			0x30,
			0x68,
			0x14,
			0xd1,
			0xa3,
			0x9d,
			0x44,
			0x9c,
			0x38,
			0x9b,
			0x7c,
			0xb4,
			0x18,
			0x7c,
			0xd2,
			0x13,
			0xb2,
			0x66,
			0x24,
			0x44,
			0x09,
			0xc4,
			0x12,
			0xc5,
			0xf8,
			0x61,
			0x44,
			0x4b,
			0x84,
			0x49,
			0xd1,
			0xa3,
			0xdf,
			0xb6,
			0x06,
			0xa7,
			0xcb,
			0x15,
			0x0e,
			0xa1,
			0xb6,
			0x99,
			0x5f,
			0xb4,
			0xd4,
			0xc2,
			0xfb,
			0xbc,
			0x3e,
			0xa9,
			0xe4,
			0x74,
			0x04,
			0x6f,
			0x9d,
			0x43,
			0x8b,
			0x5a,
			0xc3,
			0x4e,
			0x7f,
			0x53,
			0x71,
			0x5b,
			0x96,
			0xdc,
			0x3b,
			0xff,
			0xf3,
			0xa8,
			0x1f,
			0xcd,
			0xeb,
			0xbd,
			0x53,
			0x29,
			0x9c,
			0xe0,
			0x9c,
			0x3b,
			0x44,
			0xaa,
			0x14,
			0x72,
			0xc9,
			0xfd,
			0x0d,
			0xb5,
			0x6d,
			0x81,
			0xd5,
			0x07,
			0x40,
			0x7d,
			0x3f,
			0x67,
			0xa1,
			0x03,
			0x78,
			0x9c,
			0x01,
			0x31,
			0x00,
			0xce,
			0xff,
			0x31,
			0x30,
			0x30,
			0x36,
			0x34,
			0x34,
			0x20,
			0x70,
			0x72,
			0x6f,
			0x62,
			0x65,
			0x2e,
			0x74,
			0x78,
			0x74,
			0x00,
			0x73,
			0x32,
			0x45,
			0xb5,
			0xd4,
			0x45,
			0x55,
			0x8d,
			0x5e,
			0xd9,
			0xc6,
			0x98,
			0x92,
			0xdb,
			0x5c,
			0xac,
			0xb1,
			0x8a,
			0x05,
			0xc6,
			0xde,
			0x8f,
			0x70,
			0xd8,
			0xf1,
			0x3b,
			0x76,
			0x2b,
			0x3d,
			0xa2,
			0x20,
			0xa1,
			0xde,
			0xfa,
			0x15,
			0xc2,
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
			0x3e,
			0x34,
			0x68,
			0x38,
			0x8a,
			0x66,
			0xc6,
			0x47,
			0x5d,
			0x2c,
			0x1f,
			0xdb,
			0x8f,
			0xb7,
			0x28,
			0x6b,
			0xc0,
			0xae,
			0x1f,
			0x93,
			0x4b,
			0x63,
			0x52,
			0x35,
			0x8c,
			0xc9,
			0x8e,
			0x4e,
			0x5e,
			0x82,
			0x3b,
			0x69,
		};

		[[nodiscard]] auto probe_identity(
			const std::string_view   aHex,
			const git_hash_algorithm aAlgorithm) -> application::git_commit_id
		{
			return *parse_object<application::git_commit_id>(
				aHex,
				aAlgorithm);
		}

		[[nodiscard]] auto probe_pack_identity(
			const std::string_view   aHex,
			const git_hash_algorithm aAlgorithm) -> application::git_pack_id
		{
			return *parse_object<application::git_pack_id>(
				aHex,
				aAlgorithm);
		}

		[[nodiscard]] auto probe_tree_identity(
			const std::string_view   aHex,
			const git_hash_algorithm aAlgorithm) -> application::git_tree_id
		{
			return *parse_object<application::git_tree_id>(
				aHex,
				aAlgorithm);
		}

		class exact_probe_cleanup final
		{
		public:
			exact_probe_cleanup(
				std::filesystem::path aRepository,
				std::filesystem::path aSpool)
				: Repository{ std::move(aRepository) }
				, Spool{ std::move(aSpool) }
			{
			}

			exact_probe_cleanup(const exact_probe_cleanup&) = delete;
			auto operator=(const exact_probe_cleanup&)
				-> exact_probe_cleanup& = delete;

			~exact_probe_cleanup()
			{
				if (!Complete && !Retained) {
					static_cast<void>(cleanup());
				}
			}

			auto repository_created(
				exact_artifact_identity aIdentity) noexcept -> void
			{
				RepositoryIdentity = std::move(aIdentity);
			}

			auto spool_created(
				exact_artifact_identity aIdentity) noexcept -> void
			{
				SpoolIdentity = std::move(aIdentity);
			}

			auto retain() noexcept -> void
			{
				Retained = true;
			}

			[[nodiscard]] auto cleanup() noexcept -> bool
			{
				auto spoolClean = true;
				if (SpoolIdentity.has_value()) {
					spoolClean = quarantine_and_remove_exact(
						Spool,
						*SpoolIdentity,
						false);
					if (spoolClean) {
						SpoolIdentity.reset();
					}
				}
				auto repositoryClean = true;
				if (RepositoryIdentity.has_value()) {
					repositoryClean = quarantine_and_remove_exact(
						Repository,
						*RepositoryIdentity,
						true);
					if (repositoryClean) {
						RepositoryIdentity.reset();
					}
				}
				Complete = spoolClean && repositoryClean;
				return Complete;
			}

		private:
			std::filesystem::path                  Repository;
			std::filesystem::path                  Spool;
			std::optional<exact_artifact_identity> RepositoryIdentity;
			std::optional<exact_artifact_identity> SpoolIdentity;
			bool                                   Retained = false;
			bool                                   Complete = false;
		};

		auto installed_git_process::capability_probe(
			const std::stop_token aStop)
			-> git_process_result<void>
		{
			auto boundary = process_boundary_lock{ IsolationRoot, aStop };
			if (!boundary.valid()) {
				return std::unexpected{
					aStop.stop_requested()
						? git_process_failure::cancelled
						: git_process_failure::invalid_configuration
				};
			}
			const auto probe =
				[&](const git_hash_algorithm            aAlgorithm,
					const std::span<const std::uint8_t> aPackBytes,
					const std::string_view              aPackHex,
					const std::string_view              aCommitHex,
					const std::string_view              aTreeHex)
				-> git_process_result<void> {
				if (aStop.stop_requested()) {
					return std::unexpected{
						git_process_failure::cancelled
					};
				}
				std::random_device random;
				const auto         presence =
					[](const std::filesystem::path& aPath)
					-> std::optional<bool> {
					std::error_code error;
					const auto      status = std::filesystem::symlink_status(aPath, error);
					if (
						error
						&& error
							!= std::errc::no_such_file_or_directory) {
						return std::nullopt;
					}
					return !error
						&& status.type()
						!= std::filesystem::file_type::not_found;
				};
				application::git_operation_identity  operation{ };
				std::filesystem::path                repository;
				std::filesystem::path                expectedSpool;
				std::unique_ptr<exact_probe_cleanup> cleanup;
				constexpr std::size_t                maximumProbePathAttempts = 8U;
				for (
					std::size_t attempt = 0U;
					attempt < maximumProbePathAttempts;
					++attempt) {
					if (aStop.stop_requested()) {
						return std::unexpected{
							git_process_failure::cancelled
						};
					}
					for (auto& byte : operation.Bytes) {
						byte = static_cast<std::uint8_t>(random());
					}
					if (!application::valid_identity(operation)) {
						operation.Bytes.front() = 1U;
					}
#if defined(BPR_INSTALLED_GIT_PROCESS_FAULT_INJECTION)
					std::error_code collisionMarkerError;
					if (
						attempt == 0U
						&& std::filesystem::exists(
							IsolationRoot / "inject-probe-collision",
							collisionMarkerError)
						&& !collisionMarkerError) {
						operation.Bytes.fill(0x0cU);
					}
#endif
					repository = RepositoriesRoot
						/ (lower_hex(operation.Bytes) + ".git");
					expectedSpool = IncomingRoot
						/ (lower_hex(operation.Bytes) + ".pack.part");
					const auto repositoryBefore = presence(repository);
					const auto spoolBefore      = presence(expectedSpool);
					if (
						!repositoryBefore.has_value()
						|| !spoolBefore.has_value()) {
						return std::unexpected{
							git_process_failure::invalid_configuration
						};
					}
					if (*repositoryBefore || *spoolBefore) {
						continue;
					}

					auto candidateCleanup = std::make_unique<exact_probe_cleanup>(
						repository,
						expectedSpool);
					const auto spoolWrite = write_new_private_file(
						expectedSpool,
						std::as_bytes(aPackBytes));
					if (!spoolWrite.Created) {
						continue;
					}
					if (!spoolWrite.Identity.has_value()) {
						candidateCleanup->retain();
						return std::unexpected{
							git_process_failure::invalid_repository
						};
					}
					candidateCleanup->spool_created(
						*spoolWrite.Identity);
					if (!spoolWrite.Complete) {
						return std::unexpected{
							git_process_failure::standard_input
						};
					}
					if (
						exact_identity(
							expectedSpool,
							exact_artifact_kind::regular_file)
						!= spoolWrite.Identity) {
						return std::unexpected{
							git_process_failure::invalid_repository
						};
					}
					const auto initialized = initialize_owned_bare_repository(
						{ .Repository = repository, .Algorithm = aAlgorithm },
						aStop);
					if (!initialized.has_value()) {
						if (
							initialized.error()
							== git_process_failure::invalid_request) {
							continue;
						}
						if (
							initialized.error()
							== git_process_failure::reap_failure) {
							candidateCleanup->retain();
						}
						return std::unexpected{ initialized.error() };
					}
					candidateCleanup->repository_created(*initialized);
					cleanup = std::move(candidateCleanup);
					break;
				}
				if (cleanup == nullptr) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
#if defined(BPR_INSTALLED_GIT_PROCESS_FAULT_INJECTION)
				std::error_code reapMarkerError;
				if (
					std::filesystem::exists(
						IsolationRoot / "inject-probe-reap-failure",
						reapMarkerError)
					&& !reapMarkerError) {
					cleanup->retain();
					return std::unexpected{
						git_process_failure::reap_failure
					};
				}
#endif
				const auto pack    = probe_pack_identity(aPackHex, aAlgorithm);
				const auto commit  = probe_identity(aCommitHex, aAlgorithm);
				const auto indexed = index_pack(
					{
						.Repository        = repository,
						.Operation         = operation,
						.SpoolBytes        = aPackBytes.size(),
						.MaximumInputBytes = aPackBytes.size(),
						.ExpectedPack      = pack,
					},
					aStop);
				const auto                         inspected    = indexed.has_value()
					? inspect_commit(
						  { .Repository = repository, .Commit = commit },
						  aStop)
					: git_process_result<
						  application::git_commit_inspection>{
						  std::unexpected{
							  git_process_failure::unsupported_git }
					  };
				const auto                         ancestry     = inspected.has_value()
					? is_ancestor(
						  {
							  .Repository = repository,
							  .Ancestor   = commit,
							  .Descendant = commit,
						  },
						  aStop)
					: git_process_result<git_ancestry>{
						  std::unexpected{
							  git_process_failure::unsupported_git }
					  };
				const auto                         connectivity = ancestry.has_value()
					? verify_connectivity(
						  {
							  .Repository = repository,
							  .Base       = commit,
							  .Head       = commit,
						  },
						  aStop)
					: git_process_result<void>{
						  std::unexpected{
							  git_process_failure::unsupported_git }
					  };
				const application::git_staging_ref probeRef{
					.Operation = operation,
					.Endpoint  = application::git_private_ref_endpoint::base,
				};
				const std::array<
					application::git_ref_mutation,
					1U>
						   create{
							   application::git_ref_write{
								   .Ref           = probeRef,
								   .DesiredObject = commit,
								   .ExpectedOld   = application::git_ref_expected_absent{ },
							   }
						   };
				const auto created  = connectivity.has_value()
						&& ancestry == git_ancestry::ancestor
						&& inspected->Tree
							== probe_tree_identity(aTreeHex, aAlgorithm)
					? update_refs(
						  { .Repository = repository, .Mutations = create },
						  aStop)
					: git_process_result<void>{
						  std::unexpected{
							  git_process_failure::unsupported_git }
					  };
				const auto observed = created.has_value()
					? inspect_ref(
						  { .Repository = repository, .Ref = probeRef },
						  aStop)
					: git_process_result<
						  std::optional<git_commit_id>>{
						  std::unexpected{
							  git_process_failure::unsupported_git }
					  };
				const std::array<
					application::git_ref_mutation,
					1U>
						   remove{
							   application::git_ref_remove{
								   .Ref         = probeRef,
								   .ExpectedOld = commit,
							   }
						   };
				const auto removed = observed.has_value() && *observed == commit
					? update_refs(
						  { .Repository = repository, .Mutations = remove },
						  aStop)
					: git_process_result<void>{
						  std::unexpected{
							  git_process_failure::unsupported_git }
					  };
				const auto absent  = removed.has_value()
					? inspect_ref(
						  { .Repository = repository, .Ref = probeRef },
						  aStop)
					: git_process_result<
						  std::optional<git_commit_id>>{
						  std::unexpected{
							  git_process_failure::unsupported_git }
					  };

				const auto reaped =
					[](const auto& aResult) {
						return !aResult.has_value()
							&& aResult.error()
							== git_process_failure::reap_failure;
					};
				if (
					reaped(indexed) || reaped(inspected)
					|| reaped(ancestry) || reaped(connectivity)
					|| reaped(created)
					|| reaped(observed) || reaped(removed)
					|| reaped(absent)) {
					cleanup->retain();
					return std::unexpected{
						git_process_failure::reap_failure
					};
				}
#if defined(BPR_INSTALLED_GIT_PROCESS_FAULT_INJECTION)
				std::error_code substitutionMarkerError;
				if (
					std::filesystem::exists(
						IsolationRoot
							/ "inject-probe-post-create-substitution",
						substitutionMarkerError)
					&& !substitutionMarkerError) {
					const auto      displacedRepository = RepositoriesRoot / ".displaced-owned-probe.git";
					const auto      displacedSpool      = IncomingRoot / ".displaced-owned-probe.pack.part";
					std::error_code repositoryRenameError;
					std::error_code spoolRenameError;
					std::filesystem::rename(
						repository,
						displacedRepository,
						repositoryRenameError);
					std::filesystem::rename(
						expectedSpool,
						displacedSpool,
						spoolRenameError);
					if (
						repositoryRenameError || spoolRenameError
						|| !make_private_directory(repository)
						|| !write_private_file(
							repository / "replacement-canary",
							"replacement-repository-canary")
						|| !write_private_file(
							expectedSpool,
							"replacement-spool-canary")) {
						cleanup->retain();
						return std::unexpected{
							git_process_failure::invalid_repository
						};
					}
				}
#endif
				const auto cleaned = cleanup->cleanup();
				if (!indexed.has_value()) {
					return std::unexpected{ indexed.error() };
				}
				if (!inspected.has_value()) {
					return std::unexpected{ inspected.error() };
				}
				if (!ancestry.has_value()) {
					return std::unexpected{ ancestry.error() };
				}
				if (!connectivity.has_value()) {
					return std::unexpected{ connectivity.error() };
				}
				if (!created.has_value()) {
					return std::unexpected{ created.error() };
				}
				if (!observed.has_value()) {
					return std::unexpected{ observed.error() };
				}
				if (!removed.has_value()) {
					return std::unexpected{ removed.error() };
				}
				if (!absent.has_value()) {
					return std::unexpected{ absent.error() };
				}
				if (absent->has_value()) {
					return std::unexpected{
						git_process_failure::invalid_request
					};
				}
				if (!cleaned) {
					return std::unexpected{
						git_process_failure::invalid_repository
					};
				}
				return { };
			};

			const auto sha1 = probe(
				git_hash_algorithm::sha1,
				probe_pack,
				"e248b08f09a75116fdb2397c928a84f6a93f6c34",
				"826bb464b84352d60b3d7c56481a599a838d998d",
				"4ce9ffbf7ccd31debb0a343022131f0fde64e35d");
			if (!sha1.has_value()) {
				return sha1;
			}
			return probe(
				git_hash_algorithm::sha256,
				probe_pack_sha256,
				"3e3468388a66c6475d2c1fdb8fb7286bc0ae1f934b6352358cc98e4e5e823b69",
				"e4cd01b387db796924a8a2a9e819f44f8b6f8501c86c6a66eabbc334d751dbb8",
				"d1b1a86a6b5182208ff0345ff6f64d9c48b9d058e0e8a88fbaefcf192384aa8d");
		}

		using detail::parse_version;

		[[nodiscard]] auto supported_version(
			const std::array<std::uint32_t, 3U>& aVersion) noexcept -> bool
		{
			return aVersion[0] > 2U
				|| (aVersion[0] == 2U && aVersion[1] >= 39U);
		}

		[[nodiscard]] auto prepare_isolation(
			const std::filesystem::path& aIsolation) -> bool
		{
			if (
				!canonical_existing(aIsolation).has_value()
				|| !private_directory(aIsolation)) {
				return false;
			}
			const std::array directories{
				aIsolation / "home",
				aIsolation / "xdg",
				aIsolation / "tmp",
				aIsolation / "work",
				aIsolation / "templates",
				aIsolation / "hooks",
				aIsolation / "incoming",
				aIsolation / "incoming" / "v1",
				aIsolation / "repositories",
				aIsolation / "repositories" / "v1",
			};
			// The isolation's global configuration is the adapter's own — the
			// system one is written too but `GIT_CONFIG_NOSYSTEM` keeps Git
			// from reading it — and on Windows it carries the one setting Git
			// needs there: a ref under `refs/betterpullreview/v1/stage/<sha-256>/`
			// beneath a cache under `%LOCALAPPDATA%` or `%TEMP%` is longer than
			// MAX_PATH, and without `core.longpaths` Git cannot create the
			// directory for its lock file (BPR-0437).
#if defined(Q_OS_WIN)
			constexpr std::string_view globalConfiguration
				= "[core]\n\tlongpaths = true\n";
#else
			constexpr std::string_view globalConfiguration{ };
#endif
			const std::array files{
				std::pair{ aIsolation / "config-system", std::string_view{ } },
				std::pair{ aIsolation / "config-global", globalConfiguration },
				std::pair{ aIsolation / "attributes-system", std::string_view{ } },
			};
			const std::array emptyPolicyDirectories{
				aIsolation / "templates",
				aIsolation / "hooks",
			};

			const auto missing =
				[](const std::filesystem::path& aPath) {
					std::error_code error;
					const auto      status = std::filesystem::symlink_status(aPath, error);
					return (
							   !error
							   && status.type()
								   == std::filesystem::file_type::not_found)
						|| error
						== std::errc::no_such_file_or_directory;
				};
			for (const auto& directory : directories) {
				if (!missing(directory) && !private_directory(directory)) {
					return false;
				}
			}
			for (const auto& [file, contents] : files) {
				if (!missing(file) && (!exact_identity(file, exact_artifact_kind::regular_file) || !read_exact_file(file, contents))) {
					return false;
				}
			}
			for (const auto& directory : emptyPolicyDirectories) {
				if (!missing(directory) && !empty_private_directory(directory)) {
					return false;
				}
			}

			for (const auto& directory : directories) {
				if (!make_private_directory(directory)) {
					return false;
				}
			}
			for (const auto& [file, contents] : files) {
				// Another Git command can be reading this shared policy. Adopting
				// its verified bytes must not truncate it or require a write handle.
				if (missing(file)) {
					const auto created = write_new_private_file(file, std::as_bytes(std::span{ contents }));
					if (created.Created && !created.Complete) {
						return false;
					}
				}
				if (!exact_identity(file, exact_artifact_kind::regular_file)
					|| !read_exact_file(file, contents)) {
					return false;
				}
			}
			return std::all_of(
				emptyPolicyDirectories.begin(),
				emptyPolicyDirectories.end(),
				empty_private_directory);
		}

		[[nodiscard]] auto runner_config(
			const std::filesystem::path&                aExecutable,
			const std::filesystem::path&                aIsolation,
			std::optional<std::filesystem::path>        aExecPath,
			const std::optional<std::filesystem::path>& aWindowsSystemRoot)
			-> runner_configuration
		{
			return {
				.Executable        = aExecutable,
				.WorkingDirectory  = aIsolation / "work",
				.Home              = aIsolation / "home",
				.Xdg               = aIsolation / "xdg",
				.Temporary         = aIsolation / "tmp",
				.SystemConfig      = aIsolation / "config-system",
				.GlobalConfig      = aIsolation / "config-global",
				.Attributes        = aIsolation / "attributes-system",
				.Templates         = aIsolation / "templates",
				.Hooks             = aIsolation / "hooks",
				.ExecPath          = std::move(aExecPath),
				.WindowsSystemRoot = aWindowsSystemRoot,
			};
		}

		/// [[BPR-1172]]. The publication catalog's own store: one BPR-owned
		/// bare repository per object format. The bound checkout's objects are
		/// read through `GIT_ALTERNATE_OBJECT_DIRECTORIES` for one command at a
		/// time, so its configuration, hooks, refs and index are never
		/// consulted and nothing is written there; the store never records the
		/// checkout either.
		class installed_git_publication final
			: public application::publication_candidate_port,
			  public application::repository_skill_port,
			  public application::local_draft_git_port
		{
		public:
			installed_git_publication(
				std::filesystem::path           aIsolationRoot,
				std::unique_ptr<process_worker> aWorker)
				: IsolationRoot{ std::move(aIsolationRoot) }
				, PublicationRoot{ IsolationRoot / "publication" / "v1" }
				, TemplatesRoot{ IsolationRoot / "templates" }
				, HooksRoot{ IsolationRoot / "hooks" }
				, Worker{ std::move(aWorker) }
			{
			}

			[[nodiscard]] auto list_commit(
				const application::publication_repository& aRepository,
				const core::git_commit_oid&                aCommit,
				const std::stop_token                      aStop)
				-> application::publication_git_result<application::publication_commit_listing> override
			{
				if (!aCommit.valid() || aCommit.algorithm() != aRepository.Algorithm) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				const auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				return list_commit_in(*context, aCommit, aStop);
			}

			/// RFC-BPR-0108. Merge bases of a local draft's head and target
			/// tip, in the private store with the worktree's and the chain's
			/// objects as alternates. Nothing is fetched.
			[[nodiscard]] auto merge_bases(
				const application::local_draft_repository& aRepository,
				const core::git_commit_oid&                aLeft,
				const core::git_commit_oid&                aRight,
				const std::stop_token                      aStop)
				-> application::publication_git_result<std::vector<core::git_commit_oid>> override
			{
				if (!aLeft.valid() || !aRight.valid() || aLeft.algorithm() != aRepository.Algorithm || aRight.algorithm() != aRepository.Algorithm) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				const auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				const auto left  = std::string{ core::canonical_hex(aLeft).view() };
				const auto right = std::string{ core::canonical_hex(aRight).view() };
				for (const auto& commit : { left, right }) {
					auto type = run(*context, { "cat-file", "-t", commit }, standard_output_limit, aStop);
					if (!type) {
						return failure(type.error().Failure == application::publication_git_failure::cancelled ? application::publication_git_failure::cancelled
																											   : application::publication_git_failure::object_unavailable,
									   type.error().Detail);
					}
					if (*type != "commit\n") {
						return failure(application::publication_git_failure::object_unavailable);
					}
				}
				// `merge-base --all` exits 1 with no output when the commits
				// share no history; that is an answer, not a failure.
				auto output = run(*context, { "merge-base", "--all", left, right }, standard_output_limit, aStop);
				if (!output) {
					if (output.error().Failure == application::publication_git_failure::unavailable && output.error().Detail.empty()) {
						return std::vector<core::git_commit_oid>{ };
					}
					return std::unexpected{ missing_or(output.error()) };
				}
				auto bases = std::vector<core::git_commit_oid>{ };
				auto rest  = std::string_view{ *output };
				while (!rest.empty()) {
					const auto end = rest.find('\n');
					if (end == std::string_view::npos) {
						return failure(application::publication_git_failure::malformed);
					}
					const auto base = core::parse_git_commit_oid(rest.substr(0U, end));
					if (!base || base->algorithm() != aRepository.Algorithm) {
						return failure(application::publication_git_failure::malformed);
					}
					if (bases.size() >= application::maximum_local_draft_merge_bases) {
						return failure(application::publication_git_failure::bounds);
					}
					bases.push_back(*base);
					rest.remove_prefix(end + 1U);
				}
				return bases;
			}

			[[nodiscard]] auto list_tree_of(
				const application::local_draft_repository& aRepository,
				const core::git_commit_oid&                aCommit,
				const std::stop_token                      aStop)
				-> application::publication_git_result<application::publication_commit_listing> override
			{
				if (!aCommit.valid() || aCommit.algorithm() != aRepository.Algorithm) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				const auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				return list_commit_in(*context, aCommit, aStop);
			}

			[[nodiscard]] auto read_blob(
				const application::local_draft_repository& aRepository,
				const core::git_entry_oid&                 aBlob,
				const std::uint64_t                        aMaximumBytes,
				const std::stop_token                      aStop)
				-> application::publication_git_result<std::vector<std::uint8_t>> override
			{
				if (!aBlob.valid() || aBlob.algorithm() != aRepository.Algorithm) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				const auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				const auto blob = std::string{ core::canonical_hex(aBlob).view() };
				auto       type = run(*context, { "cat-file", "-t", blob }, standard_output_limit, aStop);
				if (!type) {
					return std::unexpected{ missing_or(type.error()) };
				}
				if (*type != "blob\n") {
					return failure(application::publication_git_failure::object_unavailable);
				}
				auto size = run(*context, { "cat-file", "-s", blob }, standard_output_limit, aStop);
				if (!size) {
					return std::unexpected{ missing_or(size.error()) };
				}
				auto        bytes = std::uint64_t{ 0U };
				const auto* first = size->data();
				const auto* last  = size->data() + size->size() - (size->ends_with('\n') ? 1U : 0U);
				if (const auto parsed = std::from_chars(first, last, bytes); parsed.ec != std::errc{ } || parsed.ptr != last) {
					return failure(application::publication_git_failure::malformed);
				}
				if (bytes > aMaximumBytes) {
					return failure(application::publication_git_failure::bounds);
				}
				auto content = run(*context, { "cat-file", "blob", blob }, static_cast<std::size_t>(bytes) + 1U, aStop);
				if (!content) {
					return std::unexpected{ missing_or(content.error()) };
				}
				if (content->size() != bytes) {
					return failure(application::publication_git_failure::malformed);
				}
				return std::vector<std::uint8_t>(content->begin(), content->end());
			}

			/// Owner, 2026-12-08: "slow to load". One `cat-file --batch-check`
			/// and one `cat-file --batch` in the same private store, in place
			/// of three runs per blob; each answer is the one `read_blob` gives.
			[[nodiscard]] auto read_blobs(
				const application::local_draft_repository& aRepository,
				const std::span<const core::git_entry_oid> aBlobs,
				const std::uint64_t                        aMaximumBytes,
				const std::uint64_t                        aMaximumTotal,
				const std::stop_token                      aStop)
				-> application::publication_git_result<std::vector<application::publication_git_result<std::vector<std::uint8_t>>>> override
			{
				using one_read = application::publication_git_result<std::vector<std::uint8_t>>;
				auto read      = std::vector<one_read>{ };
				if (aBlobs.empty()) {
					return read;
				}
				auto asked = std::string{ };
				for (const auto& blob : aBlobs) {
					if (!blob.valid() || blob.algorithm() != aRepository.Algorithm) {
						return failure(application::publication_git_failure::invalid_repository);
					}
					asked += std::string{ core::canonical_hex(blob).view() } + '\n';
				}
				const auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				auto checked = run(*context, { "cat-file", "--batch-check" }, aBlobs.size() * 128U + 1024U, aStop, std::move(asked));
				if (!checked) {
					return std::unexpected{ checked.error() };
				}
				// One line per blob: "<oid> <type> <size>", or "<oid> missing".
				auto lines = std::vector<std::string_view>{ };
				for (auto rest = std::string_view{ *checked }; !rest.empty();) {
					const auto end = rest.find('\n');
					if (end == std::string_view::npos) {
						return failure(application::publication_git_failure::malformed);
					}
					lines.push_back(rest.substr(0U, end));
					rest.remove_prefix(end + 1U);
				}
				if (lines.size() != aBlobs.size()) {
					return failure(application::publication_git_failure::malformed);
				}
				auto sizes = std::vector<std::uint64_t>{ };
				auto batch = std::string{ };
				auto total = std::uint64_t{ 0U };
				auto bound = std::size_t{ 0U };
				for (std::size_t index = 0U; index < aBlobs.size() && total <= aMaximumTotal; ++index) {
					const auto hex  = std::string{ core::canonical_hex(aBlobs[index]).view() };
					const auto line = lines[index];
					if (line == hex + " missing") {
						read.emplace_back(std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::object_unavailable } });
						continue;
					}
					const auto blob = hex + " blob ";
					auto       size = std::uint64_t{ 0U };
					if (!line.starts_with(hex + " ")) {
						return failure(application::publication_git_failure::malformed);
					}
					if (!line.starts_with(blob)) {
						read.emplace_back(std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::object_unavailable } });
						continue;
					}
					const auto digits = line.substr(blob.size());
					if (const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), size); parsed.ec != std::errc{ } || parsed.ptr != digits.data() + digits.size()) {
						return failure(application::publication_git_failure::malformed);
					}
					if (size > aMaximumBytes) {
						read.emplace_back(std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::bounds } });
						continue;
					}
					// Its place, filled from the batch below.
					read.emplace_back(std::vector<std::uint8_t>{ });
					sizes.push_back(size);
					batch += hex + '\n';
					total += size;
					bound += static_cast<std::size_t>(size) + blob.size() + 32U;
				}
				if (sizes.empty()) {
					return read;
				}
				auto content = run(*context, { "cat-file", "--batch" }, bound + 1024U, aStop, std::move(batch));
				if (!content) {
					return std::unexpected{ content.error() };
				}
				auto rest = std::string_view{ *content };
				auto next = std::size_t{ 0U };
				for (auto& entry : read) {
					if (!entry || next >= sizes.size()) {
						continue;
					}
					const auto size = sizes[next++];
					const auto end  = rest.find('\n');
					if (end == std::string_view::npos || !rest.substr(0U, end).ends_with(" blob " + std::to_string(size)) || rest.size() < end + 1U + size + 1U || rest[end + 1U + size] != '\n') {
						return failure(application::publication_git_failure::malformed);
					}
					const auto bytes = rest.substr(end + 1U, static_cast<std::size_t>(size));
					entry            = std::vector<std::uint8_t>(bytes.begin(), bytes.end());
					rest.remove_prefix(end + 1U + size + 1U);
				}
				return read;
			}

			/// [[BPR-1916]]. The commit's skills, read in the private store
			/// with the checkout's objects as an alternate: nothing of what the
			/// checkout has checked out is read.
			[[nodiscard]] auto read_skills(
				const application::publication_repository& aRepository,
				const core::git_commit_oid&                aCommit,
				const std::stop_token                      aStop)
				-> application::publication_git_result<std::vector<application::repository_skill_file>> override
			{
				if (!aCommit.valid() || aCommit.algorithm() != aRepository.Algorithm) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				const auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				const auto commit = std::string{ core::canonical_hex(aCommit).view() };
				const auto type   = run(*context, { "cat-file", "-t", commit }, standard_output_limit, aStop);
				// A well-formed commit the checkout's objects cannot name is one
				// it does not have: the clone has not fetched the base.
				if (!type && type.error().Failure == application::publication_git_failure::unavailable) {
					return failure(application::publication_git_failure::object_unavailable, type.error().Detail);
				}
				if (!type) {
					return std::unexpected{ type.error() };
				}
				if (*type != "commit\n") {
					return failure(application::publication_git_failure::object_unavailable);
				}
				auto arguments = std::vector<std::string>{ "ls-tree", "-r", "-z", "--full-tree", commit, "--" };
				for (const auto root : application::repository_skill_roots) {
					arguments.push_back(":(literal)" + std::string{ root });
				}
				const auto listed = run_arguments(*context, std::move(arguments), maximum_listing_bytes, aStop);
				if (!listed) {
					return std::unexpected{ missing_or(listed.error()) };
				}
				struct folder
				{
					std::string              Root;
					std::string              Name;
					std::string              Object;
					std::vector<std::string> Supporting;
					/// [[BPR-2463]]. The object of each listed file that is
					/// a regular blob, by its place in `Supporting`.
					std::vector<std::pair<std::size_t, std::string>> SupportingObjects;
				};
				auto folders = std::vector<folder>{ };
				auto rest    = std::string_view{ *listed };
				while (!rest.empty()) {
					const auto end = rest.find('\0');
					if (end == std::string_view::npos) {
						return failure(application::publication_git_failure::malformed);
					}
					const auto record = rest.substr(0U, end);
					rest.remove_prefix(end + 1U);
					const auto tab    = record.find('\t');
					const auto first  = record.find(' ');
					const auto second = first == std::string_view::npos ? std::string_view::npos : record.find(' ', first + 1U);
					if (tab == std::string_view::npos || second == std::string_view::npos || second > tab) {
						return failure(application::publication_git_failure::malformed);
					}
					const auto mode   = record.substr(0U, first);
					const auto kind   = record.substr(first + 1U, second - first - 1U);
					const auto object = record.substr(second + 1U, tab - second - 1U);
					const auto path   = record.substr(tab + 1U);
					const auto root   = std::ranges::find_if(application::repository_skill_roots, [path](const std::string_view aRoot) {
						return path.size() > aRoot.size() + 1U && path.starts_with(aRoot) && path[aRoot.size()] == '/';
					});
					if (root == application::repository_skill_roots.end()) {
						continue;
					}
					const auto inside = path.substr(root->size() + 1U);
					const auto slash  = inside.find('/');
					if (slash == std::string_view::npos || slash == 0U) {
						continue;
					}
					const auto name  = inside.substr(0U, slash);
					const auto file  = inside.substr(slash + 1U);
					auto       found = std::ranges::find_if(folders, [&](const folder& aFolder) { return aFolder.Root == *root && aFolder.Name == name; });
					if (found == folders.end()) {
						if (folders.size() == application::maximum_repository_skills) {
							continue;
						}
						folders.push_back({ .Root = std::string{ *root }, .Name = std::string{ name } });
						found = std::prev(folders.end());
					}
					// A link or a submodule is never read: only a regular blob.
					if (file == "SKILL.md" && kind == "blob" && (mode == "100644" || mode == "100755")) {
						found->Object = std::string{ object };
					} else if (file != "SKILL.md" && found->Supporting.size() < application::maximum_repository_skill_files) {
						if (kind == "blob" && (mode == "100644" || mode == "100755")) {
							found->SupportingObjects.emplace_back(found->Supporting.size(), std::string{ object });
						}
						found->Supporting.emplace_back(file);
					}
				}
				// [[BPR-2463]]. A blob's bytes when it is at most `aLimit`;
				// nothing for a larger one. A failed read fails the whole.
				const auto blob = [&](const std::string& aObject, const std::size_t aLimit) -> application::publication_git_result<std::optional<std::string>> {
					const auto size = run(*context, { "cat-file", "-s", aObject }, standard_output_limit, aStop);
					if (!size) {
						return std::unexpected{ missing_or(size.error()) };
					}
					auto       bytes  = std::uint64_t{ 0U };
					const auto parsed = std::from_chars(size->data(), size->data() + size->size(), bytes);
					if (parsed.ec != std::errc{ } || bytes > aLimit) {
						return std::optional<std::string>{ };
					}
					auto text = run(*context, { "cat-file", "blob", aObject }, static_cast<std::size_t>(bytes) + 1U, aStop);
					if (!text) {
						return std::unexpected{ missing_or(text.error()) };
					}
					return std::optional{ std::move(*text) };
				};
				auto reads  = application::maximum_repository_skill_file_reads;
				auto skills = std::vector<application::repository_skill_file>{ };
				for (auto& entry : folders) {
					if (entry.Object.empty()) {
						continue;
					}
					const auto size = run(*context, { "cat-file", "-s", entry.Object }, standard_output_limit, aStop);
					if (!size) {
						return std::unexpected{ missing_or(size.error()) };
					}
					auto       bytes  = std::uint64_t{ 0U };
					const auto parsed = std::from_chars(size->data(), size->data() + size->size(), bytes);
					if (parsed.ec != std::errc{ } || bytes > core::maximum_review_skill_bytes) {
						continue;
					}
					auto text = run(*context, { "cat-file", "blob", entry.Object }, static_cast<std::size_t>(bytes) + 1U, aStop);
					if (!text) {
						return std::unexpected{ missing_or(text.error()) };
					}
					auto files = std::vector<core::skill_file>{ };
					auto total = std::size_t{ 0U };
					for (const auto& [index, object] : entry.SupportingObjects) {
						if (reads == 0U || !core::valid_skill_file_path(entry.Supporting[index])) {
							continue;
						}
						--reads;
						auto read = blob(object, std::min(core::maximum_skill_file_bytes, core::maximum_skill_files_bytes - total));
						if (!read) {
							return std::unexpected{ read.error() };
						}
						if (*read) {
							total += (*read)->size();
							files.push_back({ .Path = entry.Supporting[index], .Bytes = std::move(**read) });
						}
					}
					skills.push_back({ .Root = std::move(entry.Root), .Folder = std::move(entry.Name), .Text = std::move(*text), .Supporting = std::move(entry.Supporting), .Files = std::move(files) });
				}
				return skills;
			}

			[[nodiscard]] auto write_blob(
				const application::publication_repository& aRepository,
				const core::git_entry_oid&                 aExpected,
				const std::span<const std::uint8_t>        aBytes,
				const std::stop_token                      aStop)
				-> application::publication_git_result<void> override
			{
				if (!aExpected.valid() || aExpected.algorithm() != aRepository.Algorithm) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				const auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				auto stored = run(*context, { "hash-object", "-t", "blob", "-w", "--no-filters", "--stdin" }, standard_output_limit, aStop,
								  std::string{ reinterpret_cast<const char*>(aBytes.data()), aBytes.size() });
				if (!stored) {
					return std::unexpected{ stored.error() };
				}
				return matches(*stored, core::canonical_hex(aExpected).view());
			}

			[[nodiscard]] auto write_tree(
				const application::publication_repository&   aRepository,
				const application::publication_tree_request& aRequest,
				const std::stop_token                        aStop)
				-> application::publication_git_result<void> override
			{
				const auto algorithm = aRepository.Algorithm;
				if (!aRequest.Base.valid() || aRequest.Base.algorithm() != algorithm || !aRequest.Expected.valid() || aRequest.Expected.algorithm() != algorithm
					|| aRequest.Changes.size() + aRequest.Deletions.size() > core::maximum_git_tree_entries) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				auto records = std::string{ };
				for (const auto& change : aRequest.Changes) {
					if (!change.Object.valid() || change.Object.algorithm() != algorithm || !core::valid_git_entry_mode(change.Mode) || change.Path.empty()
						|| change.Path.find('\0') != std::string::npos) {
						return failure(application::publication_git_failure::invalid_repository);
					}
					records.append(octal(change.Mode)).append(" ").append(core::canonical_hex(change.Object).view()).append("\t").append(change.Path);
					records.push_back('\0');
				}
				const auto zero = std::string(algorithm == core::git_hash_algorithm::sha1 ? 40U : 64U, '0');
				for (const auto& deletion : aRequest.Deletions) {
					if (deletion.empty() || deletion.find('\0') != std::string::npos) {
						return failure(application::publication_git_failure::invalid_repository);
					}
					records.append("0 ").append(zero).append("\t").append(deletion);
					records.push_back('\0');
				}
				auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				// One private index at a time, shared by no checkout.
				auto boundary = process_boundary_lock{ IsolationRoot, aStop };
				if (!boundary.valid()) {
					return failure(aStop.stop_requested() ? application::publication_git_failure::cancelled : application::publication_git_failure::unavailable);
				}
				const auto index = IsolationRoot / "tmp" / "publication-index";
				auto       error = std::error_code{ };
				std::filesystem::remove(index, error);
				if (error) {
					return failure(application::publication_git_failure::unavailable);
				}
				context->Index     = path_text(index);
				const auto cleanup = [&index] {
					auto ignored = std::error_code{ };
					std::filesystem::remove(index, ignored);
				};
				const auto base = run(*context, { "read-tree", core::canonical_hex(aRequest.Base).view() }, standard_output_limit, aStop);
				if (!base) {
					cleanup();
					return std::unexpected{ missing_or(base.error()) };
				}
				if (!records.empty()) {
					const auto updated = run(*context, { "update-index", "-z", "--index-info" }, standard_output_limit, aStop, std::move(records));
					if (!updated) {
						cleanup();
						return std::unexpected{ updated.error() };
					}
				}
				const auto written = run(*context, { "write-tree" }, standard_output_limit, aStop);
				cleanup();
				if (!written) {
					return std::unexpected{ missing_or(written.error()) };
				}
				return matches(*written, core::canonical_hex(aRequest.Expected).view());
			}

			[[nodiscard]] auto write_commit(
				const application::publication_repository& aRepository,
				const core::git_commit_content&            aCommit,
				const core::git_commit_oid&                aExpected,
				const std::stop_token                      aStop)
				-> application::publication_git_result<void> override
			{
				if (!aExpected.valid() || aExpected.algorithm() != aRepository.Algorithm || aCommit.Tree.algorithm() != aRepository.Algorithm
					|| !core::encode_git_commit(aCommit).has_value()) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				context->Signatures = {
					{ "GIT_AUTHOR_NAME", aCommit.Author.Name },
					{ "GIT_AUTHOR_EMAIL", aCommit.Author.Email },
					{ "GIT_AUTHOR_DATE", git_date(aCommit.Author) },
					{ "GIT_COMMITTER_NAME", aCommit.Committer.Name },
					{ "GIT_COMMITTER_EMAIL", aCommit.Committer.Email },
					{ "GIT_COMMITTER_DATE", git_date(aCommit.Committer) },
				};
				auto arguments = std::vector<std::string>{ "commit-tree", "--no-gpg-sign", std::string{ core::canonical_hex(aCommit.Tree).view() } };
				for (const auto& parent : aCommit.Parents) {
					arguments.emplace_back("-p");
					arguments.emplace_back(core::canonical_hex(parent).view());
				}
				const auto written = run_arguments(*context, std::move(arguments), standard_output_limit, aStop, aCommit.Message);
				if (!written) {
					return std::unexpected{ missing_or(written.error()) };
				}
				return matches(*written, core::canonical_hex(aExpected).view());
			}

			[[nodiscard]] auto diff_trees(
				const application::publication_repository& aRepository,
				const core::git_tree_oid&                  aFrom,
				const core::git_tree_oid&                  aTo,
				const std::stop_token                      aStop)
				-> application::publication_git_result<std::vector<std::uint8_t>> override
			{
				if (!aFrom.valid() || !aTo.valid() || aFrom.algorithm() != aRepository.Algorithm || aTo.algorithm() != aRepository.Algorithm) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				const auto context = prepare(aRepository, aStop);
				if (!context) {
					return std::unexpected{ context.error() };
				}
				auto patch = run(*context,
								 { "diff-tree", "-r", "-p", "--binary", "--full-index", "--no-ext-diff", "--no-textconv", "--no-renames", "--no-color", core::canonical_hex(aFrom).view(),
								   core::canonical_hex(aTo).view() },
								 application::maximum_publication_patch_bytes, aStop);
				if (!patch) {
					return std::unexpected{ missing_or(patch.error()) };
				}
				return std::vector<std::uint8_t>(patch->begin(), patch->end());
			}

		private:
			static constexpr std::size_t maximum_commit_object_bytes = 1024U * 1024U;
			static constexpr std::size_t maximum_listing_bytes       = 64U * 1024U * 1024U;

			struct command_context
			{
				std::filesystem::path Store;
				std::string           SourceObjects;
				/// A private index for this command, when one is in use.
				std::string Index;
				/// Author and committer fields for `commit-tree`.
				std::vector<std::pair<std::string, std::string>> Signatures;
			};

			[[nodiscard]] auto list_commit_in(const command_context& aContext, const core::git_commit_oid& aCommit, const std::stop_token aStop)
				-> application::publication_git_result<application::publication_commit_listing>
			{
				const auto commit = std::string{ core::canonical_hex(aCommit).view() };
				auto       type   = run(aContext, { "cat-file", "-t", commit }, standard_output_limit, aStop);
				if (!type) {
					return std::unexpected{ missing_or(type.error()) };
				}
				if (*type != "commit\n") {
					return failure(application::publication_git_failure::object_unavailable);
				}
				auto object = run(aContext, { "cat-file", "commit", commit }, maximum_commit_object_bytes, aStop);
				if (!object) {
					return std::unexpected{ missing_or(object.error()) };
				}
				const auto text   = std::string_view{ *object };
				const auto length = aCommit.byte_count() * 2U;
				if (!text.starts_with("tree ") || text.size() < 6U + length || text[5U + length] != '\n') {
					return failure(application::publication_git_failure::malformed);
				}
				const auto tree = core::parse_git_tree_oid(text.substr(5U, length));
				if (!tree || tree->algorithm() != aCommit.algorithm()) {
					return failure(application::publication_git_failure::malformed);
				}
				auto entries = list_tree(aContext, *tree, aStop);
				if (!entries) {
					return std::unexpected{ entries.error() };
				}
				return application::publication_commit_listing{
					.CommitObject = std::vector<std::uint8_t>(object->begin(), object->end()),
					.Tree         = *tree,
					.Entries      = std::move(*entries),
				};
			}

			[[nodiscard]] static auto octal(const std::uint32_t aMode) -> std::string
			{
				auto text  = std::string{ };
				auto value = aMode;
				do {
					text.insert(text.begin(), static_cast<char>('0' + (value & 7U)));
					value >>= 3U;
				} while (value != 0U);
				return text;
			}

			/// Git's raw date: seconds and a signed hhmm offset.
			[[nodiscard]] static auto git_date(const core::git_signature& aSignature) -> std::string
			{
				const auto minutes = aSignature.OffsetMinutes < 0 ? -aSignature.OffsetMinutes : aSignature.OffsetMinutes;
				auto       text    = std::to_string(aSignature.Seconds) + (aSignature.OffsetMinutes < 0 ? " -" : " +");
				text.push_back(static_cast<char>('0' + minutes / 600));
				text.push_back(static_cast<char>('0' + (minutes / 60) % 10));
				text.push_back(static_cast<char>('0' + (minutes % 60) / 10));
				text.push_back(static_cast<char>('0' + minutes % 10));
				return text;
			}

			/// Git's one-line answer must be exactly the expected identity.
			[[nodiscard]] static auto matches(const std::string_view aOutput, const std::string_view aExpected) -> application::publication_git_result<void>
			{
				if (aOutput.size() != aExpected.size() + 1U || aOutput.back() != '\n') {
					return failure(application::publication_git_failure::malformed);
				}
				if (aOutput.substr(0U, aExpected.size()) != aExpected) {
					return failure(application::publication_git_failure::identity_mismatch);
				}
				return { };
			}

			[[nodiscard]] static auto failure(
				const application::publication_git_failure aFailure,
				std::string                                aDetail = { })
				-> std::unexpected<application::publication_git_error>
			{
				return std::unexpected{ application::publication_git_error{ .Failure = aFailure, .Detail = std::move(aDetail) } };
			}

			[[nodiscard]] static auto translate(const git_process_error& aError) -> application::publication_git_error
			{
				switch (aError.Code) {
				case git_process_failure::cancelled:
					return { .Failure = application::publication_git_failure::cancelled };
				case git_process_failure::standard_output_limit:
					return { .Failure = application::publication_git_failure::bounds };
				case git_process_failure::object_unavailable:
					return { .Failure = application::publication_git_failure::object_unavailable, .Detail = aError.Detail };
				case git_process_failure::malformed_output:
					return { .Failure = application::publication_git_failure::malformed, .Detail = aError.Detail };
				default:
					return { .Failure = application::publication_git_failure::unavailable, .Detail = aError.Detail };
				}
			}

			/// A command that failed on a missing object says so; anything
			/// else keeps its own category.
			[[nodiscard]] static auto missing_or(const application::publication_git_error& aError) -> application::publication_git_error
			{
				if (aError.Failure == application::publication_git_failure::unavailable && aError.Detail.find("ot a valid object name") != std::string::npos) {
					return { .Failure = application::publication_git_failure::object_unavailable, .Detail = aError.Detail };
				}
				return aError;
			}

			[[nodiscard]] auto run(
				const command_context&                        aContext,
				const std::initializer_list<std::string_view> aArguments,
				const std::size_t                             aOutputLimit,
				const std::stop_token                         aStop,
				std::string                                   aInput = { })
				-> application::publication_git_result<std::string>
			{
				auto arguments = std::vector<std::string>{ };
				for (const auto argument : aArguments) {
					arguments.emplace_back(argument);
				}
				return run_arguments(aContext, std::move(arguments), aOutputLimit, aStop, std::move(aInput));
			}

			/// Runs one plumbing command in the private store with the
			/// checkout's objects as a read-only alternate.
			[[nodiscard]] auto run_arguments(
				const command_context&   aContext,
				std::vector<std::string> aArguments,
				const std::size_t        aOutputLimit,
				const std::stop_token    aStop,
				std::string              aInput = { })
				-> application::publication_git_result<std::string>
			{
				auto arguments = common_git_arguments(aContext.Store, HooksRoot);
				std::ranges::move(aArguments, std::back_inserter(arguments));
				if (!empty_private_directory(TemplatesRoot) || !empty_private_directory(HooksRoot)) {
					return failure(application::publication_git_failure::unavailable);
				}
				auto environment = std::vector<std::pair<std::string, std::string>>{ { "GIT_ALTERNATE_OBJECT_DIRECTORIES", aContext.SourceObjects } };
				if (!aContext.Index.empty()) {
					environment.emplace_back("GIT_INDEX_FILE", aContext.Index);
				}
				environment.insert(environment.end(), aContext.Signatures.begin(), aContext.Signatures.end());
				auto result = Worker->submit(
					process_request{
						.Arguments           = std::move(arguments),
						.Input               = memory_input{ std::move(aInput) },
						.Timeout             = pack_process_timeout,
						.StandardOutputLimit = aOutputLimit,
						.Environment         = std::move(environment),
					},
					aStop);
				if (!result) {
					return std::unexpected{ translate(result.error()) };
				}
				return std::move(result->StandardOutput);
			}

			[[nodiscard]] auto prepare(
				const application::publication_repository& aRepository,
				const std::stop_token                      aStop)
				-> application::publication_git_result<command_context>
			{
				if (aRepository.Algorithm != core::git_hash_algorithm::sha1 && aRepository.Algorithm != core::git_hash_algorithm::sha256) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				const auto objects = checkout_objects(aRepository.Checkout);
				if (!objects) {
					return failure(application::publication_git_failure::invalid_repository);
				}
				const auto algorithm = aRepository.Algorithm == core::git_hash_algorithm::sha1 ? git_hash_algorithm::sha1 : git_hash_algorithm::sha256;
				const auto store     = PublicationRoot / (algorithm == git_hash_algorithm::sha1 ? "sha1.git" : "sha256.git");
				if (!valid_store(store, algorithm)) {
					auto boundary = process_boundary_lock{ IsolationRoot, aStop };
					if (!boundary.valid()) {
						return failure(aStop.stop_requested() ? application::publication_git_failure::cancelled : application::publication_git_failure::unavailable);
					}
					if (!valid_store(store, algorithm) && !initialize_store(store, algorithm, aStop)) {
						return failure(aStop.stop_requested() ? application::publication_git_failure::cancelled : application::publication_git_failure::unavailable);
					}
				}
				return command_context{ .Store = store, .SourceObjects = path_text(*objects) };
			}

			/// RFC-BPR-0108. The worktree's objects and each borrowed clone's,
			/// in order, as one alternates list.
			[[nodiscard]] auto prepare(
				const application::local_draft_repository& aRepository,
				const std::stop_token                      aStop)
				-> application::publication_git_result<command_context>
			{
				auto context = prepare(application::publication_repository{ .Checkout = aRepository.Checkout, .Algorithm = aRepository.Algorithm }, aStop);
				if (!context) {
					return context;
				}
#if defined(Q_OS_WIN)
				constexpr auto separator = ';';
#else
				constexpr auto separator = ':';
#endif
				for (const auto& clone : aRepository.Borrowed) {
					const auto objects = checkout_objects(clone);
					if (!objects) {
						return failure(application::publication_git_failure::invalid_repository);
					}
					context->SourceObjects += separator;
					context->SourceObjects += path_text(*objects);
				}
				return context;
			}

			[[nodiscard]] auto valid_store(const std::filesystem::path& aStore, const git_hash_algorithm aAlgorithm) const -> bool
			{
				std::error_code error;
				return private_directory(aStore) && private_directory(aStore / "objects") && private_directory(aStore / "refs")
					&& read_exact_file(aStore / "config", repository_config(aAlgorithm)) && read_exact_file(aStore / "HEAD", "ref: refs/heads/main\n")
					&& !std::filesystem::exists(aStore / "objects" / "info" / "alternates", error) && !error
					&& !std::filesystem::exists(aStore / "objects" / "info" / "http-alternates", error) && !error
					&& !std::filesystem::exists(aStore / "info" / "grafts", error) && !error && !std::filesystem::exists(aStore / "shallow", error) && !error;
			}

			[[nodiscard]] auto initialize_store(const std::filesystem::path& aStore, const git_hash_algorithm aAlgorithm, const std::stop_token aStop) -> bool
			{
				if (!make_private_directory(IsolationRoot / "publication") || !make_private_directory(PublicationRoot)) {
					return false;
				}
				std::error_code error;
				if (std::filesystem::exists(aStore, error) || error || !make_private_directory(aStore)) {
					return false;
				}
				const auto initialized = Worker->submit(
					process_request{
						.Arguments = {
							"init",
							"--bare",
							"--quiet",
							"--initial-branch=main",
							aAlgorithm == git_hash_algorithm::sha1 ? "--object-format=sha1" : "--object-format=sha256",
							"--template=" + path_text(TemplatesRoot),
							path_text(aStore),
						},
						.Input   = memory_input{ },
						.Timeout = process_timeout,
					},
					aStop);
				return initialized.has_value() && initialized->StandardOutput.empty() && write_private_file(aStore / "config", repository_config(aAlgorithm))
					&& write_private_file(aStore / "HEAD", "ref: refs/heads/main\n") && valid_store(aStore, aAlgorithm);
			}

			[[nodiscard]] auto list_tree(
				const command_context&    aContext,
				const core::git_tree_oid& aTree,
				const std::stop_token     aStop)
				-> application::publication_git_result<std::vector<core::git_tree_entry>>
			{
				const auto tree   = std::string{ core::canonical_hex(aTree).view() };
				auto       output = run(aContext, { "ls-tree", "-r", "-z", "--full-tree", tree }, maximum_listing_bytes, aStop);
				if (!output) {
					return std::unexpected{ missing_or(output.error()) };
				}
				auto entries = std::vector<core::git_tree_entry>{ };
				auto rest    = std::string_view{ *output };
				while (!rest.empty()) {
					const auto end = rest.find('\0');
					if (end == std::string_view::npos) {
						return failure(application::publication_git_failure::malformed);
					}
					const auto record = rest.substr(0U, end);
					rest.remove_prefix(end + 1U);
					const auto tab    = record.find('\t');
					const auto first  = record.find(' ');
					const auto second = first == std::string_view::npos ? std::string_view::npos : record.find(' ', first + 1U);
					if (tab == std::string_view::npos || second == std::string_view::npos || second > tab) {
						return failure(application::publication_git_failure::malformed);
					}
					const auto modeText = record.substr(0U, first);
					const auto type     = record.substr(first + 1U, second - first - 1U);
					const auto object   = core::parse_git_entry_oid(record.substr(second + 1U, tab - second - 1U));
					auto       mode     = std::uint32_t{ 0 };
					const auto parsed   = std::from_chars(modeText.data(), modeText.data() + modeText.size(), mode, 8);
					if (parsed.ec != std::errc{ } || parsed.ptr != modeText.data() + modeText.size() || !object || object->algorithm() != aTree.algorithm()
						|| (type != "blob" && type != "commit") || (type == "commit") != (mode == core::git_mode_gitlink)) {
						return failure(application::publication_git_failure::malformed);
					}
					if (entries.size() == core::maximum_git_tree_entries) {
						return failure(application::publication_git_failure::bounds);
					}
					entries.push_back({ .Path = std::string{ record.substr(tab + 1U) }, .Mode = mode, .Object = *object });
				}
				return entries;
			}

			std::filesystem::path           IsolationRoot;
			std::filesystem::path           PublicationRoot;
			std::filesystem::path           TemplatesRoot;
			std::filesystem::path           HooksRoot;
			std::unique_ptr<process_worker> Worker;
		};

		struct bootstrapped_git
		{
			application::git_installation   Installation;
			std::filesystem::path           Isolation;
			std::unique_ptr<process_worker> Worker;
			/// [[BPR-1842]]. What the worker was configured from.
			std::filesystem::path                ResolvedGit;
			std::optional<std::filesystem::path> ExecPath;
			std::optional<std::filesystem::path> SystemRoot;
		};

		/// Prepares the isolation root, resolves the installed Git through its
		/// own exec path and admits its version: what every installed-Git
		/// catalog needs before its first command.
		[[nodiscard]] auto bootstrap_installed_git(
			const std::filesystem::path&                    aGitExecutable,
			const std::filesystem::path&                    aIsolationRoot,
			const std::optional<std::filesystem::path>&     aWindowsSystemRoot,
			const std::stop_token                           aStop,
			std::shared_ptr<application::insights_observer> aInsights = { })
			-> std::expected<bootstrapped_git, application::git_process_error>
		{
			const auto isolation = canonical_existing(aIsolationRoot);
			const auto candidate = canonical_existing(aGitExecutable);
			if (
				!isolation.has_value() || !candidate.has_value()
				|| !private_directory(*isolation)
				|| !regular_executable(*candidate)
				|| !prepare_isolation(*isolation)) {
				return std::unexpected{
					application::git_process_failure::
						invalid_configuration
				};
			}
#if defined(Q_OS_WIN)
			const auto systemRoot = aWindowsSystemRoot.has_value()
				? canonical_existing(*aWindowsSystemRoot)
				: std::nullopt;
			if (!systemRoot.has_value()) {
				return std::unexpected{
					application::git_process_failure::
						invalid_configuration
				};
			}
#else
			static_cast<void>(aWindowsSystemRoot);
			const auto systemRoot = std::optional<std::filesystem::path>{ };
#endif

			auto bootstrapConfig = runner_config(
				*candidate,
				*isolation,
				std::nullopt,
				systemRoot);
			bootstrapConfig.Insights  = aInsights;
			auto       bootstrap      = process_worker{ std::move(bootstrapConfig) };
			const auto execPathResult = bootstrap.submit(
				process_request{
					.Arguments = { "--exec-path" },
					.Input     = memory_input{ },
					.Timeout   = process_timeout,
				},
				aStop);
			if (!execPathResult.has_value()) {
				return std::unexpected{ std::move(execPathResult.error()) };
			}
			if (
				execPathResult->StandardOutput.empty()
				|| execPathResult->StandardOutput.back() != '\n') {
				return std::unexpected{
					application::git_process_failure::unsupported_git
				};
			}
			const auto execPathText = std::string_view{ execPathResult->StandardOutput }.substr(
				0U,
				execPathResult->StandardOutput.size() - 1U);
			if (
				execPathText.empty()
				|| execPathText.find('\n') != std::string_view::npos
				|| execPathText.find('\r') != std::string_view::npos) {
				return std::unexpected{
					application::git_process_failure::standard_output_limit
				};
			}
			const auto execPath = canonical_existing(
				path_from_text(execPathText));
			if (!execPath.has_value()) {
				return std::unexpected{
					application::git_process_failure::invalid_configuration
				};
			}
			const auto resolvedGit = resolve_canonical_existing(
				*execPath
#if defined(Q_OS_WIN)
				/ "git.exe"
#else
				/ "git"
#endif
			);
			if (
				!resolvedGit.has_value()
				|| !regular_executable(*resolvedGit)) {
				return std::unexpected{
					application::git_process_failure::unsupported_git
				};
			}

			auto workerConfig = runner_config(
				*resolvedGit,
				*isolation,
				execPath,
				systemRoot);
			workerConfig.Insights       = aInsights;
			auto       worker           = std::make_unique<process_worker>(std::move(workerConfig));
			const auto matchingExecPath = worker->submit(
				process_request{
					.Arguments = { "--exec-path" },
					.Input     = memory_input{ },
					.Timeout   = process_timeout,
				},
				aStop);
			const auto versionResult = worker->submit(
				process_request{
					.Arguments = { "--version" },
					.Input     = memory_input{ },
					.Timeout   = process_timeout,
				},
				aStop);
			const auto expectedExecPath = path_text(*execPath) + "\n";
			if (!matchingExecPath.has_value()) {
				return std::unexpected{ std::move(matchingExecPath.error()) };
			}
			if (!versionResult.has_value()) {
				return std::unexpected{ std::move(versionResult.error()) };
			}
			if (
				matchingExecPath->StandardOutput
				!= expectedExecPath) {
				return std::unexpected{
					application::git_process_failure::unsupported_git
				};
			}
			const auto version = parse_version(versionResult->StandardOutput);
			if (!version.has_value() || !supported_version(*version)) {
				return std::unexpected{
					application::git_process_failure::unsupported_git
				};
			}

			return bootstrapped_git{
				.Installation = {
					.VersionMajor = (*version)[0],
					.VersionMinor = (*version)[1],
					.VersionPatch = (*version)[2],
				},
				.Isolation   = *isolation,
				.Worker      = std::move(worker),
				.ResolvedGit = *resolvedGit,
				.ExecPath    = execPath,
				.SystemRoot  = systemRoot,
			};
		}
	}

	auto workspace_refusal_check_name(const workspace_refusal_check aCheck) noexcept -> std::string_view
	{
		switch (aCheck) {
		case workspace_refusal_check::none:                        return "none";
		case workspace_refusal_check::invalid_path:                return "invalid-path";
		case workspace_refusal_check::neighbourhood_parent_shared: return "neighbourhood-parent-shared";
		case workspace_refusal_check::neighbourhood_not_private:   return "neighbourhood-not-private";
		case workspace_refusal_check::neighbourhood_not_created:   return "neighbourhood-not-created";
		case workspace_refusal_check::data_folder_not_private:     return "data-folder-not-private";
		case workspace_refusal_check::registry_not_private:        return "registry-not-private";
		case workspace_refusal_check::registry_unexpected_entry:   return "registry-unexpected-entry";
		case workspace_refusal_check::unrecorded_leftover:         return "unrecorded-leftover";
		case workspace_refusal_check::record_not_private:          return "record-not-private";
		case workspace_refusal_check::record_malformed:            return "record-malformed";
		case workspace_refusal_check::record_moved:                return "record-moved";
		case workspace_refusal_check::record_cleanup_failed:       return "record-cleanup-failed";
		case workspace_refusal_check::limit_reached:               return "limit-reached";
		case workspace_refusal_check::lock_unavailable:            return "lock-unavailable";
		}
		return "unknown";
	}

	auto recover_installed_agent_workspaces(
		const std::filesystem::path& aRegistry,
		const std::filesystem::path& aNeighbourhood,
		const std::stop_token        aStop,
		workspace_recovery_refusal*  aRefusal)
		-> std::expected<workspace_recovery_statistics, workspace_ownership_failure>
	{
#if defined(Q_OS_UNIX) || defined(Q_OS_WIN)
		try {
			if (aStop.stop_requested()) {
				return std::unexpected{ workspace_ownership_failure::cancelled };
			}
			if (!prepare_workspace_registry(aRegistry, aNeighbourhood, aRefusal)) {
				return std::unexpected{ workspace_ownership_failure::repair_required };
			}
			auto boundary = process_boundary_lock{ aRegistry, aStop };
			if (!boundary.valid()) {
				if (aStop.stop_requested()) {
					return std::unexpected{ workspace_ownership_failure::cancelled };
				}
				return refuse_recovery(aRefusal, workspace_refusal_check::lock_unavailable, aRegistry, workspace_ownership_failure::unavailable);
			}
			return recover_workspaces_locked(aRegistry, aNeighbourhood, aStop, aRefusal);
		} catch (...) {
			return std::unexpected{ workspace_ownership_failure::unavailable };
		}
#else
		static_cast<void>(aRegistry);
		static_cast<void>(aNeighbourhood);
		static_cast<void>(aStop);
		static_cast<void>(aRefusal);
		return std::unexpected{ workspace_ownership_failure::unavailable };
#endif
	}

	namespace {
		/// [[BPR-2293]]. Seconds since the epoch of a file time.
		[[nodiscard]] auto file_time_seconds(const std::filesystem::file_time_type aTime) -> std::int64_t
		{
			const auto system = std::chrono::system_clock::now() + std::chrono::duration_cast<std::chrono::system_clock::duration>(aTime - std::filesystem::file_time_type::clock::now());
			return std::chrono::duration_cast<std::chrono::seconds>(system.time_since_epoch()).count();
		}

		class installed_retained_workspace_files final : public application::retained_workspace_files_port
		{
		public:
			explicit installed_retained_workspace_files(installed_git_process_configuration aConfiguration)
				: Registry{ aConfiguration.WorkspaceOwnershipRegistry.value_or(std::filesystem::path{ }) }
				, Owners{ aConfiguration.WorkspaceOwners ? aConfiguration.WorkspaceOwners : make_installed_workspace_owners() }
				, Configuration{ std::move(aConfiguration) }
			{
				Configuration.Admissions = make_installed_git_admissions();
			}

			[[nodiscard]] auto measure(const application::owned_agent_workspace& aWorkspace, const std::stop_token aStop) -> application::retained_workspace_measure override
			{
				auto       measured = application::retained_workspace_measure{ };
				const auto path     = std::filesystem::path{ aWorkspace.Workspace.Path };
				auto       error    = std::error_code{ };
				const auto status   = std::filesystem::symlink_status(path, error);
				if (status.type() == std::filesystem::file_type::not_found) {
					measured.Present = false;
					return measured;
				}
				if (error || status.type() != std::filesystem::file_type::directory) {
					return measured;
				}
				const auto note = [&](const std::filesystem::directory_entry& aEntry) {
					auto       entryError = std::error_code{ };
					const auto written    = aEntry.last_write_time(entryError);
					if (!entryError) {
						measured.NewestSeconds = std::max(measured.NewestSeconds, file_time_seconds(written));
					}
				};
				note(std::filesystem::directory_entry{ path, error });
				auto walk    = std::filesystem::recursive_directory_iterator{ path, std::filesystem::directory_options::skip_permission_denied, error };
				auto entries = std::size_t{ 0U };
				for (; !error && walk != std::filesystem::recursive_directory_iterator{ } && entries < 4'000'000U; walk.increment(error)) {
					if ((++entries & 0xFFFU) == 0U && aStop.stop_requested()) {
						break;
					}
					auto       entryError = std::error_code{ };
					const auto kind       = walk->symlink_status(entryError).type();
					if (entryError || kind == std::filesystem::file_type::symlink) {
						continue;
					}
					if (kind == std::filesystem::file_type::regular) {
						measured.Bytes += walk->file_size(entryError);
					}
					note(*walk);
				}
				return measured;
			}

			[[nodiscard]] auto remove(const application::owned_agent_workspace& aWorkspace, const std::stop_token aStop) -> application::retained_workspace_removal override
			{
				using removal = application::retained_workspace_removal;
#if defined(Q_OS_UNIX) || defined(Q_OS_WIN)
				try {
					if (aStop.stop_requested() || !aWorkspace.LifetimeGuard || aWorkspace.Workspace.Path.empty()) {
						return removal::refused;
					}
					const auto journal = std::filesystem::path{ aWorkspace.LifetimeGuard->Path };
					const auto path    = std::filesystem::path{ aWorkspace.Workspace.Path };
					if (journal.parent_path() != Registry || journal.extension() != ".jsonl") {
						return removal::refused;
					}
					// Admit Git before taking any ownership lock. Only inspect the
					// tree after its identity and marker have been checked.
					auto        process   = make_installed_git_process(Configuration, aStop);
					auto* const git       = process ? dynamic_cast<installed_git_process*>(process->get()) : nullptr;
					const auto  unchanged = [&] {
						if (!git || !aWorkspace.Workspace.PinnedHead || !private_regular_file(path / ".git" / "bpr-owned-workspace")) {
							return false;
						}
						const auto head = git->workspace_git(path, { "rev-parse", "--verify", "HEAD^{commit}" }, aStop);
						if (!head || head->StandardOutput != std::string{ core::canonical_hex(*aWorkspace.Workspace.PinnedHead).view() } + "\n") {
							return false;
						}
						const auto refs = git->workspace_git(path, { "for-each-ref", "--count=1", "--format=%(refname)", "refs/heads", "refs/stash", "refs/tags" }, aStop);
						if (!refs || !refs->StandardOutput.empty()) {
							return false;
						}
						const auto index = git->workspace_git(path, { "ls-files", "-v", "-z" }, aStop);
						if (!index || !all_index_entries_checked(index->StandardOutput)) {
							return false;
						}
						const auto status = git->workspace_git(path, { "--no-optional-locks", "status", "--porcelain=v1", "-z", "--untracked-files=all", "--ignored=matching", "--ignore-submodules=none" }, aStop);
						return status && status->StandardOutput.empty() && !aStop.stop_requested();
					};
					// One this process made: its owner holds the record's lock.
					{
						const auto lock  = std::scoped_lock{ Owners->Mutex };
						const auto found = Owners->Owners.find(aWorkspace.LifetimeGuard->Path);
						if (found != Owners->Owners.end()) {
							const auto& made  = found->second.first;
							const auto* owner = dynamic_cast<const workspace_ownership*>(found->second.second.get());
							if (made.Workspace.Path != aWorkspace.Workspace.Path || owner == nullptr || !stored_marker_named(owner->Record, aWorkspace.OwnershipMarker)
								|| !owner->directories_match() || !retained_identity_names(aWorkspace.DirectoryIdentity.Opaque, owner->Record.Child)
								|| !workspace_marker_names(path / ".git" / "bpr-owned-workspace", owner->Record) || !unchanged()
								|| !found->second.second->cleanup()) {
								return removal::refused;
							}
							Owners->Owners.erase(found);
							return removal::removed;
						}
					}
					const auto token         = journal.stem().string();
					const auto neighbourhood = aWorkspace.ParentDirectory.parent_path();
					if (aWorkspace.ParentDirectory != neighbourhood / ("betterpullreview-agent-" + token) || path != aWorkspace.ParentDirectory / "workspace") {
						return removal::refused;
					}
					if (absent(journal)) {
						return absent(path) && absent(aWorkspace.ParentDirectory) ? removal::gone : removal::refused;
					}
					auto boundary = process_boundary_lock{ Registry, aStop };
					if (!boundary.valid() || !admit_workspace_object(journal, false, workspace_refusal_check::record_not_private, nullptr)) {
						return removal::refused;
					}
					workspace_descriptor descriptor{ open_journal(journal) };
					if (!descriptor.valid()) {
						return removal::refused;
					}
					if (!journal_lock(descriptor.get(), true)) {
						return lock_busy() ? removal::in_use : removal::refused;
					}
					auto record = load_workspace_record(descriptor.get(), Registry, neighbourhood, token, true);
					if (!record || record->Phase != 7U || !workspace_private_directory(path) || ownership_id(path, exact_artifact_kind::directory) != record->Child
						|| !retained_identity_names(aWorkspace.DirectoryIdentity.Opaque, record->Child)
						|| !stored_marker_named(*record, aWorkspace.OwnershipMarker)
						|| !workspace_marker_names(path / ".git" / "bpr-owned-workspace", *record) || !unchanged()) {
						return removal::refused;
					}
					workspace_ownership owner{ Registry, neighbourhood, std::move(*record), descriptor.get() };
					static_cast<void>(descriptor.release());
					return owner.cleanup_locked() ? removal::removed : removal::refused;
				} catch (...) {
					return removal::refused;
				}
#else
				static_cast<void>(aWorkspace);
				static_cast<void>(aStop);
				return removal::refused;
#endif
			}

		private:
			std::filesystem::path                       Registry;
			std::shared_ptr<installed_workspace_owners> Owners;
			installed_git_process_configuration         Configuration;
		};
	} // namespace

	auto make_installed_retained_workspace_files(installed_git_process_configuration aConfiguration)
		-> std::unique_ptr<application::retained_workspace_files_port>
	{
		return std::make_unique<installed_retained_workspace_files>(std::move(aConfiguration));
	}

	auto prepare_installed_agent_workspace_ownership(
		const std::filesystem::path&                                aRegistry,
		const application::agent_workspace_materialization_request& aRequest,
		const std::stop_token                                       aStop)
		-> std::expected<std::unique_ptr<installed_agent_workspace_ownership>, workspace_ownership_failure>
	{
#if defined(Q_OS_UNIX) || defined(Q_OS_WIN)
		try {
			if (aStop.stop_requested()) {
				return std::unexpected{ workspace_ownership_failure::cancelled };
			}
			if (!application::valid(aRequest) || !prepare_workspace_registry(aRegistry, aRequest.ParentDirectory)) {
				return std::unexpected{ workspace_ownership_failure::repair_required };
			}
			auto boundary = process_boundary_lock{ aRegistry, aStop };
			if (!boundary.valid()) {
				return std::unexpected{ aStop.stop_requested() ? workspace_ownership_failure::cancelled : workspace_ownership_failure::unavailable };
			}
			const auto recovered = recover_workspaces_locked(aRegistry, aRequest.ParentDirectory, aStop);
			if (!recovered) {
				return std::unexpected{ recovered.error() };
			}
			if (recovered->Live >= maximum_workspace_records) {
				return std::unexpected{ workspace_ownership_failure::capacity };
			}
			std::random_device random;
			for (std::size_t attempt = 0U; attempt < 8U; ++attempt) {
				if (aStop.stop_requested()) {
					return std::unexpected{ workspace_ownership_failure::cancelled };
				}
				std::array<std::uint8_t, 16U> nonce{ };
				for (auto& byte : nonce) {
					byte = static_cast<std::uint8_t>(random());
				}
				workspace_record record{
					.Token         = lower_hex(nonce),
					.Registry      = ownership_id(aRegistry, exact_artifact_kind::directory),
					.Neighbourhood = ownership_id(aRequest.ParentDirectory, exact_artifact_kind::directory),
					.Scope         = { aRequest.ApplicationSession.value(), aRequest.Authority.Host.value(), aRequest.Authority.Repository.value(), aRequest.Authority.PullRequest.value(), aRequest.Session.Id.value(), aRequest.Authority.Profile.value(), aRequest.Authority.ProfileRevision.value(), aRequest.Authority.Account.value(), aRequest.Authority.Viewer.value(), aRequest.Authority.Number.value() },
					.Head          = std::string{ core::canonical_hex(aRequest.Session.Binding.HeadOid).view() },
				};
				std::ranges::copy(aRequest.Authority.HostAuthority.bytes(), record.AuthorityFingerprints[0].begin());
				std::ranges::copy(aRequest.Authority.Cache.bytes(), record.AuthorityFingerprints[1].begin());
				std::ranges::copy(aRequest.Authority.Scope.bytes(), record.AuthorityFingerprints[2].begin());
				const auto journal = aRegistry / (record.Token + ".jsonl");
				const auto parent  = aRequest.ParentDirectory / ("betterpullreview-agent-" + record.Token);
				if (!absent(parent) || !absent(aRequest.ParentDirectory / (".bpr-cleanup-" + record.Token))) {
					continue;
				}
				auto                 created = journal_invalid;
				const auto           outcome = create_journal(journal, created);
				workspace_descriptor descriptor{ created };
				if (outcome == journal_creation::exists) {
					continue;
				}
				if (outcome != journal_creation::created) {
					return std::unexpected{ workspace_ownership_failure::unavailable };
				}
				const auto status = journal_stat(descriptor.get());
				if (!status || !status->Private || !journal_lock(descriptor.get(), false)) {
					return std::unexpected{ workspace_ownership_failure::repair_required };
				}
				record.File = status->File;
				auto owner  = std::make_unique<workspace_ownership>(aRegistry, aRequest.ParentDirectory, record, descriptor.get());
				static_cast<void>(descriptor.release());
				if (!owner->append(record, true) || !sync_workspace_directory(aRegistry)) {
					return std::unexpected{ workspace_ownership_failure::repair_required };
				}
				// Exclusive mkdir never adopts a pre-existing directory. A crash
				// before recording its identity preserves it and refuses admission.
				if (!create_workspace_directory(parent) || !sync_workspace_directory(aRequest.ParentDirectory)) {
					return std::unexpected{ workspace_ownership_failure::repair_required };
				}
				workspace_checkpoint("parent-created");
				record.Parent = ownership_id(parent, exact_artifact_kind::directory);
				record.Phase  = 1U;
				if (!owner->append(record)) {
					return std::unexpected{ workspace_ownership_failure::repair_required };
				}
				if (!create_workspace_directory(owner->layout().Workspace) || !sync_workspace_directory(parent)) {
					return std::unexpected{ workspace_ownership_failure::repair_required };
				}
				workspace_checkpoint("child-created");
				record.Child = ownership_id(owner->layout().Workspace, exact_artifact_kind::directory);
				record.Phase = 2U;
				if (!owner->append(record)) {
					return std::unexpected{ workspace_ownership_failure::repair_required };
				}
				return std::unique_ptr<installed_agent_workspace_ownership>{ std::move(owner) };
			}
			return std::unexpected{ workspace_ownership_failure::capacity };
		} catch (...) {
			return std::unexpected{ workspace_ownership_failure::unavailable };
		}
#else
		static_cast<void>(aRegistry);
		static_cast<void>(aRequest);
		static_cast<void>(aStop);
		return std::unexpected{ workspace_ownership_failure::unavailable };
#endif
	}

	auto capture_installed_agent_workspace_parent(
		const std::filesystem::path& aPath) noexcept
		-> std::optional<installed_agent_workspace_parent>
	{
		try {
			const auto path = canonical_existing(aPath);
			if (!path.has_value() || !private_directory(*path)) {
				return std::nullopt;
			}
			const auto identity = exact_identity(
				*path,
				exact_artifact_kind::directory);
			if (!identity.has_value()) {
				return std::nullopt;
			}
			return installed_agent_workspace_parent{
				.Path              = *path,
				.DirectoryIdentity = workspace_directory_identity(*identity),
			};
		} catch (...) {
			return std::nullopt;
		}
	}

	auto remove_installed_agent_workspace_parent(
		installed_agent_workspace_parent& aParent) noexcept -> bool
	{
		try {
			const auto identity = exact_directory_identity(
				aParent.DirectoryIdentity);
			if (
				!identity.has_value() || !empty_private_directory(aParent.Path)
				|| exact_identity(aParent.Path, exact_artifact_kind::directory)
					!= identity) {
				return false;
			}
			return quarantine_and_remove_exact(aParent.Path, *identity, false);
		} catch (...) {
			return false;
		}
	}

	/// [[BPR-1842]]. One admitted executable, by the exact files it was.
	class installed_git_admissions
	{
	public:
		/// A file as admission saw it: canonical path, size and modification time.
		struct file_fact
		{
			std::filesystem::path           Path;
			std::uintmax_t                  Size = 0U;
			std::filesystem::file_time_type Modified;

			auto operator==(const file_fact&) const -> bool = default;
		};
		struct admitted
		{
			file_fact                            Candidate;
			file_fact                            ResolvedGit;
			std::filesystem::path                Isolation;
			std::optional<std::filesystem::path> ExecPath;
			std::optional<std::filesystem::path> SystemRoot;
			application::git_installation        Installation;
		};

		[[nodiscard]] static auto fact(const std::filesystem::path& aPath) -> std::optional<file_fact>
		{
			const auto canonical = canonical_existing(aPath);
			if (!canonical || !regular_executable(*canonical)) {
				return std::nullopt;
			}
			std::error_code sizeError;
			std::error_code timeError;
			const auto      size     = std::filesystem::file_size(*canonical, sizeError);
			const auto      modified = std::filesystem::last_write_time(*canonical, timeError);
			if (sizeError || timeError) {
				return std::nullopt;
			}
			return file_fact{ .Path = *canonical, .Size = size, .Modified = modified };
		}

		/// The admission recorded for this executable and isolation root, while
		/// both executables are still the files admission saw.
		[[nodiscard]] auto find(const std::filesystem::path& aExecutable, const std::filesystem::path& aIsolation) const
			-> std::optional<admitted>
		{
			const auto candidate = fact(aExecutable);
			const auto isolation = canonical_existing(aIsolation);
			if (!candidate || !isolation) {
				return std::nullopt;
			}
			auto found = std::optional<admitted>{ };
			{
				const std::scoped_lock lock{ Mutex };
				for (const auto& entry : Entries) {
					if (entry.Candidate == *candidate && entry.Isolation == *isolation) {
						found = entry;
						break;
					}
				}
			}
			if (!found || fact(found->ResolvedGit.Path) != std::optional{ found->ResolvedGit }) {
				return std::nullopt;
			}
			return found;
		}

		void record(const std::filesystem::path& aExecutable, const bootstrapped_git& aBootstrapped)
		{
			const auto candidate = fact(aExecutable);
			const auto resolved  = fact(aBootstrapped.ResolvedGit);
			if (!candidate || !resolved) {
				return;
			}
			auto                   entry = admitted{ .Candidate = *candidate, .ResolvedGit = *resolved, .Isolation = aBootstrapped.Isolation, .ExecPath = aBootstrapped.ExecPath, .SystemRoot = aBootstrapped.SystemRoot, .Installation = aBootstrapped.Installation };
			const std::scoped_lock lock{ Mutex };
			std::erase_if(Entries, [&entry](const admitted& aEntry) { return aEntry.Candidate.Path == entry.Candidate.Path && aEntry.Isolation == entry.Isolation; });
			constexpr auto most = std::size_t{ 8U };
			if (Entries.size() == most) {
				Entries.erase(Entries.begin());
			}
			Entries.push_back(std::move(entry));
		}

	private:
		mutable std::mutex    Mutex;
		std::vector<admitted> Entries;
	};

	auto make_installed_git_admissions() -> std::shared_ptr<installed_git_admissions>
	{
		return std::make_shared<installed_git_admissions>();
	}

	auto make_installed_git_process(
		const installed_git_process_configuration& aConfiguration,
		const std::stop_token                      aStop)
		-> std::expected<
			std::unique_ptr<application::git_process_port>,
			application::git_process_error>
	{
		try {
			if (aStop.stop_requested()) {
				return std::unexpected{
					application::git_process_failure::cancelled
				};
			}
			// [[BPR-1842]]. An executable already admitted against this
			// isolation root, still the exact files it was, needs no launches
			// to admit it again: the worker is configured as admission left it.
			if (aConfiguration.Admissions) {
				if (const auto admitted = aConfiguration.Admissions->find(aConfiguration.GitExecutable, aConfiguration.IsolationRoot);
					admitted && private_directory(admitted->Isolation) && prepare_isolation(admitted->Isolation)) {
					auto configuration     = runner_config(admitted->ResolvedGit.Path, admitted->Isolation, admitted->ExecPath, admitted->SystemRoot);
					configuration.Insights = aConfiguration.Insights;
					return std::unique_ptr<application::git_process_port>{
						std::make_unique<installed_git_process>(admitted->Installation, admitted->Isolation,
																std::make_unique<process_worker>(std::move(configuration)), aConfiguration.WorkspaceOwnershipRegistry, aConfiguration.WorkspaceOwners)
					};
				}
			}
			auto bootstrapped = bootstrap_installed_git(aConfiguration.GitExecutable, aConfiguration.IsolationRoot, aConfiguration.WindowsSystemRoot, aStop, aConfiguration.Insights);
			if (!bootstrapped) {
				return std::unexpected{ std::move(bootstrapped.error()) };
			}
			auto admission = std::optional<bootstrapped_git>{ };
			if (aConfiguration.Admissions) {
				admission = bootstrapped_git{ .Installation = bootstrapped->Installation, .Isolation = bootstrapped->Isolation, .Worker = nullptr, .ResolvedGit = bootstrapped->ResolvedGit, .ExecPath = bootstrapped->ExecPath, .SystemRoot = bootstrapped->SystemRoot };
			}
			auto implementation = std::make_unique<installed_git_process>(
				bootstrapped->Installation,
				bootstrapped->Isolation,
				std::move(bootstrapped->Worker), aConfiguration.WorkspaceOwnershipRegistry, aConfiguration.WorkspaceOwners);
			const auto probe = implementation->capability_probe(aStop);
			if (!probe.has_value()) {
				if (
					probe.error()
					== application::git_process_failure::reap_failure) {
					// The worker may still own a live child and its probe files.
					// Keep the complete boundary quarantined instead of allowing
					// either its destructor or probe cleanup to race that child.
					static_cast<void>(implementation.release());
					return std::unexpected{ std::move(probe.error()) };
				}
				if (
					probe.error()
					== application::git_process_failure::cancelled) {
					return std::unexpected{ std::move(probe.error()) };
				}
				return std::unexpected{ application::git_process_error{
					application::git_process_failure::unsupported_git,
					std::move(probe.error().Detail) } };
			}
			if (admission) {
				aConfiguration.Admissions->record(aConfiguration.GitExecutable, *admission);
			}
			return std::unique_ptr<application::git_process_port>{
				std::move(implementation)
			};
		} catch (...) {
			return std::unexpected{
				application::git_process_failure::invalid_configuration
			};
		}
	}

	auto make_installed_git_local_draft_reader(const installed_git_publication_configuration& aConfiguration, const std::stop_token aStop)
		-> std::expected<std::unique_ptr<application::local_draft_git_port>, application::git_process_error>
	{
		try {
			if (aStop.stop_requested()) {
				return std::unexpected{ application::git_process_failure::cancelled };
			}
			auto bootstrapped = bootstrap_installed_git(aConfiguration.GitExecutable, aConfiguration.IsolationRoot, aConfiguration.WindowsSystemRoot, aStop);
			if (!bootstrapped) {
				return std::unexpected{ std::move(bootstrapped.error()) };
			}
			return std::unique_ptr<application::local_draft_git_port>{ std::make_unique<installed_git_publication>(bootstrapped->Isolation, std::move(bootstrapped->Worker)) };
		} catch (...) {
			return std::unexpected{ application::git_process_failure::invalid_configuration };
		}
	}

	auto make_installed_git_skill_reader(const installed_git_publication_configuration& aConfiguration, const std::stop_token aStop)
		-> std::expected<std::unique_ptr<application::repository_skill_port>, application::git_process_error>
	{
		try {
			if (aStop.stop_requested()) {
				return std::unexpected{ application::git_process_failure::cancelled };
			}
			auto bootstrapped = bootstrap_installed_git(aConfiguration.GitExecutable, aConfiguration.IsolationRoot, aConfiguration.WindowsSystemRoot, aStop);
			if (!bootstrapped) {
				return std::unexpected{ std::move(bootstrapped.error()) };
			}
			return std::unique_ptr<application::repository_skill_port>{ std::make_unique<installed_git_publication>(bootstrapped->Isolation, std::move(bootstrapped->Worker)) };
		} catch (...) {
			return std::unexpected{ application::git_process_failure::invalid_configuration };
		}
	}

	auto make_installed_git_publication(
		const installed_git_publication_configuration& aConfiguration,
		const std::stop_token                          aStop)
		-> std::expected<
			std::unique_ptr<application::publication_candidate_port>,
			application::git_process_error>
	{
		try {
			if (aStop.stop_requested()) {
				return std::unexpected{ application::git_process_failure::cancelled };
			}
			auto bootstrapped = bootstrap_installed_git(aConfiguration.GitExecutable, aConfiguration.IsolationRoot, aConfiguration.WindowsSystemRoot, aStop);
			if (!bootstrapped) {
				return std::unexpected{ std::move(bootstrapped.error()) };
			}
			return std::unique_ptr<application::publication_candidate_port>{
				std::make_unique<installed_git_publication>(bootstrapped->Isolation, std::move(bootstrapped->Worker))
			};
		} catch (...) {
			return std::unexpected{ application::git_process_failure::invalid_configuration };
		}
	}
}
