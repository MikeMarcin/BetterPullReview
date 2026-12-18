#include "bpr/adapters/git/installed_author_git.hpp"

#include "bpr/adapters/process_support/process_supervision.hpp"
#include "bpr/core/hex.hpp"

#include <QByteArray>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <array>
#include <ranges>
#include <string_view>
#include <utility>

#if defined(Q_OS_WIN)
	#include "bpr/core/review_cycle_workspace.hpp"
	#include "bpr/platform/windows_kill_on_close_job.hpp"
	#include "bpr/platform/windows_sharing_retry.hpp"
	#include "bpr/platform/windows_standard_handles.hpp"

	#include <qt_windows.h>

	#include <limits>
	#include <optional>
	#include <string>
	#include <vector>
#else
	#include "bpr/platform/unix_descriptor_sweep.hpp"

	#include <cerrno>
	#include <fcntl.h>
	#include <sys/stat.h>
	#include <unistd.h>
#endif

namespace bpr::adapters::git {
	namespace {
		using application::author_git_error;
		using application::author_git_failure;
		using application::author_git_result;

		struct run_output
		{
			int        ExitCode = -1;
			QByteArray Output;
			QByteArray Error;
		};

		[[nodiscard]] auto qt(const std::string& aText) -> QString { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); }

		[[nodiscard]] auto message_of(const run_output& aRun) -> std::string
		{
			auto text = aRun.Error.toStdString();
			if (!aRun.Output.isEmpty()) {
				text += (text.empty() ? "" : "\n") + aRun.Output.toStdString();
			}
			if (text.size() > application::maximum_author_git_message_bytes) {
				text.resize(application::maximum_author_git_message_bytes);
			}
			return text;
		}

		[[nodiscard]] auto failure(const author_git_failure aFailure, const run_output& aRun = { }) -> author_git_error
		{
			return { .Failure = aFailure, .ExitCode = aRun.ExitCode, .Message = message_of(aRun) };
		}

		/// The application's environment without what would point Git at
		/// another repository, and with Git's terminal prompt off.
		[[nodiscard]] auto author_environment() -> QProcessEnvironment
		{
			auto environment = QProcessEnvironment::systemEnvironment();
			for (const auto* const name : { "GIT_DIR", "GIT_WORK_TREE", "GIT_INDEX_FILE", "GIT_OBJECT_DIRECTORY", "GIT_ALTERNATE_OBJECT_DIRECTORIES", "GIT_NAMESPACE", "GIT_COMMON_DIR",
											"GIT_CEILING_DIRECTORIES", "GIT_DISCOVERY_ACROSS_FILESYSTEM", "GIT_EXTERNAL_DIFF", "GIT_PAGER", "PAGER" }) {
				environment.remove(QString::fromLatin1(name));
			}
			environment.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
			environment.insert(QStringLiteral("GIT_PAGER"), QStringLiteral("cat"));
			return environment;
		}

		class installed_author_git final : public application::author_git_port
		{
		public:
			installed_author_git(std::filesystem::path aGit, const author_git_deadlines aDeadlines)
				: Git{ std::move(aGit) }
				, Deadlines{ aDeadlines }
			{
			}

			auto status(const std::string& aWorktree, std::stop_token aStop) -> author_git_result<core::local_worktree_status> override
			{
				auto run = launch(aWorktree, read_flags({ "status", "--porcelain=v2", "-z", "--branch", "--untracked-files=all" }), { }, 32U * 1024U * 1024U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				auto parsed = parse_author_status(std::string_view{ run->Output.constData(), static_cast<std::size_t>(run->Output.size()) });
				if (!parsed) {
					return std::unexpected{ failure(author_git_failure::malformed, *run) };
				}
				return core::normalized(std::move(*parsed));
			}

			auto read_blob(const std::string& aWorktree, const application::author_git_blob& aBlob, const std::uint64_t aMaximum, std::stop_token aStop)
				-> author_git_result<std::optional<std::vector<std::uint8_t>>> override
			{
				if (aBlob.Path.empty() || aBlob.Path.front() == '-' || aBlob.Path.find('\n') != std::string::npos) {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				const auto object = (aBlob.Commit ? std::string{ core::canonical_hex(*aBlob.Commit).view() } : std::string{ }) + ":" + aBlob.Path;
				auto       exists = launch(aWorktree, read_flags({ "cat-file", "-e", object }), { }, 4096U, Deadlines.Read, aStop);
				if (!exists) {
					return std::unexpected{ exists.error() };
				}
				if (exists->ExitCode != 0) {
					return std::optional<std::vector<std::uint8_t>>{ };
				}
				auto run = launch(aWorktree, read_flags({ "cat-file", "blob", object }), { }, aMaximum, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				return std::optional{ std::vector<std::uint8_t>(run->Output.begin(), run->Output.end()) };
			}

			/// Owner, 2026-12-08: "slow to load". One `cat-file --batch-check`
			/// for every name, then one `cat-file --batch` for those that are
			/// blobs within the bound, in place of two runs per blob.
			auto read_blobs(const std::string& aWorktree, const std::span<const application::author_git_blob> aBlobs, const std::uint64_t aMaximum, const std::uint64_t aMaximumTotal,
							std::stop_token aStop) -> author_git_result<std::vector<std::optional<std::vector<std::uint8_t>>>> override
			{
				auto read = std::vector<std::optional<std::vector<std::uint8_t>>>(aBlobs.size());
				if (aBlobs.empty()) {
					return read;
				}
				// A name `read_blob` refuses is none here, and is never sent.
				auto names = std::vector<std::optional<std::string>>(aBlobs.size());
				auto asked = QByteArray{ };
				for (std::size_t index = 0U; index < aBlobs.size(); ++index) {
					const auto& blob = aBlobs[index];
					if (blob.Path.empty() || blob.Path.front() == '-' || blob.Path.find('\n') != std::string::npos || blob.Path.find('\0') != std::string::npos) {
						continue;
					}
					names[index] = (blob.Commit ? std::string{ core::canonical_hex(*blob.Commit).view() } : std::string{ }) + ":" + blob.Path;
					asked += QByteArray::fromStdString(*names[index]) + '\n';
				}
				if (asked.isEmpty()) {
					return read;
				}
				auto checked = launch(aWorktree, read_flags({ "cat-file", "--batch-check" }), asked, 64U * 1024U * 1024U, Deadlines.Read, aStop);
				if (!checked) {
					return std::unexpected{ checked.error() };
				}
				if (checked->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *checked) };
				}
				// One line per name sent: "<oid> <type> <size>", or the name and
				// why it is not there.
				const auto lines = checked->Output.split('\n');
				auto       line  = qsizetype{ 0 };
				auto       count = aBlobs.size();
				auto       wants = std::vector<std::size_t>{ };
				auto       batch = QByteArray{ };
				auto       total = std::uint64_t{ 0U };
				auto       bound = std::uint64_t{ 0U };
				for (std::size_t index = 0U; index < aBlobs.size(); ++index) {
					if (!names[index]) {
						continue;
					}
					if (total > aMaximumTotal) {
						count = index;
						break;
					}
					if (line >= lines.size()) {
						return std::unexpected{ failure(author_git_failure::malformed, *checked) };
					}
					const auto fields = lines[line++].split(' ');
					auto       known  = false;
					const auto size   = fields.size() == 3 ? fields[2].toULongLong(&known) : 0ULL;
					if (!known || fields[1] != "blob" || size > aMaximum) {
						continue;
					}
					wants.push_back(index);
					batch += QByteArray::fromStdString(*names[index]) + '\n';
					total += size;
					bound += size + 128U;
				}
				read.resize(count);
				if (wants.empty()) {
					return read;
				}
				auto run = launch(aWorktree, read_flags({ "cat-file", "--batch" }), batch, bound + 4096U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				// Each: its header line, its bytes, a newline. A blob gone since
				// the check says so on its header line, and is none.
				auto at = qsizetype{ 0 };
				for (const auto index : wants) {
					const auto end = run->Output.indexOf('\n', at);
					if (end < 0) {
						return std::unexpected{ failure(author_git_failure::malformed, *run) };
					}
					const auto fields = run->Output.mid(at, end - at).split(' ');
					at                = end + 1;
					auto       known  = false;
					const auto size   = fields.size() == 3 && fields[1] == "blob" ? fields[2].toLongLong(&known) : -1LL;
					if (!known) {
						continue;
					}
					if (size < 0 || static_cast<std::uint64_t>(size) > aMaximum || at + size >= run->Output.size() || run->Output[at + size] != '\n') {
						return std::unexpected{ failure(author_git_failure::malformed, *run) };
					}
					read[index] = std::vector<std::uint8_t>(run->Output.begin() + at, run->Output.begin() + at + size);
					at += size + 1;
				}
				return read;
			}

			auto changed_since(const std::string& aWorktree, const core::git_commit_oid& aCommit, std::stop_token aStop)
				-> author_git_result<std::vector<application::author_git_changed_path>> override
			{
				auto run = launch(aWorktree, read_flags({ "diff", "--name-status", "-z", "--no-renames", "--no-ext-diff", std::string{ core::canonical_hex(aCommit).view() }, "--" }), { },
								  16U * 1024U * 1024U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				auto       paths  = std::vector<application::author_git_changed_path>{ };
				const auto fields = split_nul(run->Output);
				for (std::size_t index = 0U; index + 1U < fields.size(); index += 2U) {
					const auto letter = fields[index].empty() ? 'M' : fields[index].front();
					paths.push_back({ .Path = std::string{ fields[index + 1U] }, .Original = { }, .Status = letter == 'A' ? core::local_file_status::added : letter == 'D' ? core::local_file_status::deleted
										  : letter == 'T'                                                                                                                  ? core::local_file_status::type_changed
																																										   : core::local_file_status::modified });
				}
				return paths;
			}

			auto changed_between(const std::string& aWorktree, const core::git_commit_oid& aFrom, const core::git_commit_oid& aTo, std::stop_token aStop)
				-> author_git_result<std::vector<std::string>> override
			{
				auto run = launch(aWorktree, read_flags({ "diff", "--name-only", "-z", "--no-textconv", "--no-renames", "--no-ext-diff", std::string{ core::canonical_hex(aFrom).view() }, std::string{ core::canonical_hex(aTo).view() }, "--" }), { }, 16U * 1024U * 1024U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0 || (!run->Output.isEmpty() && !run->Output.endsWith('\0'))) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				if (run->Output.count('\0') > 65536) {
					return std::unexpected{ failure(author_git_failure::bounds) };
				}
				return split_nul(run->Output);
			}

			auto history_in_progress(const std::string& aWorktree, std::stop_token aStop) -> author_git_result<std::string> override
			{
				// Resolve the per-worktree Git directory, including a linked
				// worktree. A resolved index alone cannot prove the merge ended.
				auto git = launch(aWorktree, read_flags({ "rev-parse", "--absolute-git-dir" }), { }, 32768U, Deadlines.Read, aStop);
				if (!git) {
					return std::unexpected{ git.error() };
				}
				if (git->ExitCode != 0 || !git->Output.endsWith('\n')) {
					return std::unexpected{ failure(author_git_failure::failed, *git) };
				}
				git->Output.chop(1);
				const auto folder = QDir{ QString::fromUtf8(git->Output) };
				if (!folder.isAbsolute() || !folder.exists()) {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				const auto merge  = folder.exists(QStringLiteral("MERGE_HEAD"));
				const auto rebase = folder.exists(QStringLiteral("rebase-merge")) || folder.exists(QStringLiteral("rebase-apply"));
				if (!merge && !rebase) {
					return std::string{ };
				}
				auto state  = launch(aWorktree, read_flags({ "-c", "color.status=false", "status", "--long", "--untracked-files=no" }), { }, 1024U * 1024U, Deadlines.Read, aStop);
				auto reason = std::string{ merge ? "Merge in progress." : "Rebase in progress." };
				if (state && state->ExitCode == 0) {
					for (const auto& line : state->Output.split('\n')) {
						const auto lower = line.toLower();
						if (lower.contains("merging") || lower.contains("rebase in progress") || lower.contains("unmerged") || lower.contains("rebasing")) {
							reason += " " + line.trimmed().left(512).toStdString();
							break;
						}
					}
				}
				return reason;
			}

			auto has_commit(const std::string& aWorktree, const core::git_commit_oid& aCommit, std::stop_token aStop) -> author_git_result<bool> override
			{
				auto run = launch(aWorktree, read_flags({ "cat-file", "-e", std::string{ core::canonical_hex(aCommit).view() } + "^{commit}" }), { }, 4096U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				return run->ExitCode == 0;
			}

			auto count_commits(const std::string& aWorktree, const core::git_commit_oid& aFrom, const core::git_commit_oid& aExclude, std::stop_token aStop)
				-> author_git_result<std::uint32_t> override
			{
				auto run = launch(aWorktree, read_flags({ "rev-list", "--count", std::string{ core::canonical_hex(aFrom).view() }, "^" + std::string{ core::canonical_hex(aExclude).view() }, "--" }), { }, 4096U,
								  Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				auto ok    = false;
				auto value = run->Output.trimmed().toUInt(&ok);
				if (!ok) {
					return std::unexpected{ failure(author_git_failure::malformed, *run) };
				}
				return static_cast<std::uint32_t>(value);
			}

			auto recent_subjects(const std::string& aWorktree, const std::size_t aCount, std::stop_token aStop) -> author_git_result<std::vector<std::string>> override
			{
				auto run = launch(aWorktree, read_flags({ "log", "-n", std::to_string(aCount), "--format=%s", "--no-color", "HEAD", "--" }), { }, 256U * 1024U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				auto subjects = std::vector<std::string>{ };
				if (run->ExitCode != 0) {
					// An unborn branch has no subjects.
					return subjects;
				}
				for (const auto& line : run->Output.split('\n')) {
					if (!line.trimmed().isEmpty()) {
						subjects.push_back(line.toStdString());
					}
				}
				return subjects;
			}

			auto staged_diff(const std::string& aWorktree, const std::uint64_t aMaximum, std::stop_token aStop) -> author_git_result<std::string> override
			{
				// The bound is the caller's; a longer diff is cut, not refused.
				auto run = launch(aWorktree, read_flags({ "diff", "--cached", "--no-color", "--no-ext-diff", "--no-textconv" }), { }, aMaximum, Deadlines.Read, aStop, true);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0 && run->ExitCode != -2) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				return run->Output.toStdString();
			}

			auto filtered(const std::string& aWorktree, const std::string& aPath, std::stop_token aStop) -> author_git_result<bool> override
			{
				auto run = launch(aWorktree, read_flags({ "check-attr", "-z", "filter", "--", aPath }), { }, 64U * 1024U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				const auto fields = split_nul(run->Output);
				return fields.size() >= 3U && fields[2] != "unspecified" && fields[2] != "unset";
			}

			auto hosted_tip(const std::string& aWorktree, const std::string& aUrl, const std::string& aBranch, std::stop_token aStop)
				-> author_git_result<std::optional<core::git_commit_oid>> override
			{
				if (aUrl.empty() || aUrl.front() == '-' || aBranch.empty() || aBranch.front() == '-') {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				const auto ref = "refs/heads/" + aBranch;
				auto       run = launch(aWorktree, { "ls-remote", "--heads", "--", aUrl, ref }, { }, 64U * 1024U, Deadlines.Network, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				for (const auto& line : run->Output.split('\n')) {
					const auto tab = line.indexOf('\t');
					if (tab > 0 && line.mid(tab + 1).trimmed().toStdString() == ref) {
						const auto oid = core::parse_git_commit_oid(line.left(tab).toStdString());
						if (!oid) {
							return std::unexpected{ failure(author_git_failure::malformed, *run) };
						}
						return oid;
					}
				}
				return std::optional<core::git_commit_oid>{ };
			}

			auto remote_url(const std::string& aClone, const std::string& aRemote, std::stop_token aStop) -> author_git_result<std::optional<std::string>> override
			{
				if (aRemote.empty() || aRemote.front() == '-' || aRemote.find_first_of(" \n\t=") != std::string::npos) {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				auto run = launch(aClone, read_flags({ "config", "--get", "remote." + aRemote + ".url" }), { }, 64U * 1024U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::optional<std::string>{ };
				}
				const auto url = run->Output.trimmed().toStdString();
				return url.empty() ? std::optional<std::string>{ } : std::optional{ url };
			}

			/// A path is staged as itself: `pages/[id].tsx` never also stages
			/// `pages/i.tsx`. The option, not `GIT_LITERAL_PATHSPECS` in
			/// `author_environment`, so commit and push hooks, which inherit
			/// that environment, keep the author's own pathspec rules.
			auto stage_paths(const std::string& aWorktree, const std::vector<std::string>& aPaths, std::stop_token aStop) -> author_git_result<void> override
			{
				auto arguments = std::vector<std::string>{ "--literal-pathspecs", "add", "--all", "--" };
				arguments.insert(arguments.end(), aPaths.begin(), aPaths.end());
				return expect_success(launch(aWorktree, arguments, { }, 1024U * 1024U, Deadlines.Read, aStop));
			}

			auto unstage_paths(const std::string& aWorktree, const std::vector<std::string>& aPaths, std::stop_token aStop) -> author_git_result<void> override
			{
				auto head = launch(aWorktree, read_flags({ "rev-parse", "--verify", "-q", "HEAD^{commit}" }), { }, 4096U, Deadlines.Read, aStop);
				if (!head) {
					return std::unexpected{ head.error() };
				}
				auto arguments = head->ExitCode == 0 ? std::vector<std::string>{ "--literal-pathspecs", "restore", "--staged", "--" }
													 : std::vector<std::string>{ "--literal-pathspecs", "rm", "--cached", "-r", "-q", "--ignore-unmatch", "--" };
				arguments.insert(arguments.end(), aPaths.begin(), aPaths.end());
				return expect_success(launch(aWorktree, arguments, { }, 1024U * 1024U, Deadlines.Read, aStop));
			}

			auto write_index_entry(const std::string& aWorktree, const std::string& aPath, const std::vector<std::uint8_t>& aBytes, std::stop_token aStop) -> author_git_result<void> override
			{
				if (aPath.empty() || aPath.front() == '-' || aPath.find(',') != std::string::npos || aPath.find('\n') != std::string::npos) {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				auto mode  = std::string{ "100644" };
				auto entry = launch(aWorktree, read_flags({ "ls-files", "-s", "-z", "--", aPath }), { }, 64U * 1024U, Deadlines.Read, aStop);
				if (!entry) {
					return std::unexpected{ entry.error() };
				}
				if (entry->ExitCode == 0 && entry->Output.size() > 6) {
					mode = entry->Output.left(6).toStdString();
				} else {
					auto tree = launch(aWorktree, read_flags({ "ls-tree", "-z", "HEAD", "--", aPath }), { }, 64U * 1024U, Deadlines.Read, aStop);
					if (tree && tree->ExitCode == 0 && tree->Output.size() > 6) {
						mode = tree->Output.left(6).toStdString();
					}
				}
				if (mode != "100644" && mode != "100755") {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				auto hashed = launch(aWorktree, { "hash-object", "-w", "--no-filters", "--stdin" }, QByteArray{ reinterpret_cast<const char*>(aBytes.data()), static_cast<qsizetype>(aBytes.size()) }, 4096U,
									 Deadlines.Read, aStop);
				if (!hashed) {
					return std::unexpected{ hashed.error() };
				}
				if (hashed->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *hashed) };
				}
				const auto oid = hashed->Output.trimmed().toStdString();
				if (oid.empty() || !std::ranges::all_of(oid, [](const char aChar) { return (aChar >= '0' && aChar <= '9') || (aChar >= 'a' && aChar <= 'f'); })) {
					return std::unexpected{ failure(author_git_failure::malformed, *hashed) };
				}
				return expect_success(launch(aWorktree, { "update-index", "--add", "--cacheinfo", mode + "," + oid + "," + aPath }, { }, 64U * 1024U, Deadlines.Read, aStop));
			}

			auto commit(const std::string& aWorktree, const core::local_commit_plan& aPlan, std::stop_token aStop) -> author_git_result<void> override
			{
				auto arguments = std::vector<std::string>{ "commit", "--file=-" };
				if (aPlan.Amend) {
					arguments.emplace_back("--amend");
				}
				if (!aPlan.Only.empty()) {
					// [[BPR-2112]]. These paths alone, as they are on disk:
					// what else is staged stays staged. Paths are literal.
					arguments.insert(arguments.begin(), "--literal-pathspecs");
					arguments.emplace_back("--only");
					arguments.emplace_back("--");
					arguments.insert(arguments.end(), aPlan.Only.begin(), aPlan.Only.end());
				}
				return expect_success(launch(aWorktree, arguments, QByteArray::fromStdString(aPlan.Message), 1024U * 1024U, Deadlines.Hooks, aStop, true));
			}

			auto push(const core::local_push_command& aCommand, std::stop_token aStop) -> author_git_result<void> override
			{
				// The command is the one the push line shows. It runs only when it
				// is exactly what the core builds for its directory, URL and
				// branch: never forced, no tags, no delete, one plain branch.
				// Words inside the URL or branch ("salesforce", "enforce")
				// are not options and do not refuse it.
				if (const auto rebuilt = core::make_push_command(aCommand.Directory, aCommand.Url, aCommand.Branch, aCommand.Destination, aCommand.Source); !rebuilt || *rebuilt != aCommand) {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				return expect_success(launch(aCommand.Directory, aCommand.Arguments, { }, 1024U * 1024U, Deadlines.Hooks, aStop, true));
			}

			auto ref_tip(const std::string& aClone, const std::string& aRef, std::stop_token aStop) -> author_git_result<std::optional<core::git_commit_oid>> override
			{
				if (!aRef.starts_with("refs/") || aRef.find("..") != std::string::npos || aRef.find_first_of(" \t\n^~:?*[\\@{") != std::string::npos) {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				auto run = launch(aClone, read_flags({ "rev-parse", "--verify", "-q", aRef + "^{commit}" }), { }, 4096U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::optional<core::git_commit_oid>{ };
				}
				const auto oid = core::parse_git_commit_oid(run->Output.trimmed().toStdString());
				if (!oid) {
					return std::unexpected{ failure(author_git_failure::malformed, *run) };
				}
				return oid;
			}

			auto fetch(const core::worktree_fetch_command& aCommand, std::stop_token aStop) -> author_git_result<void> override
			{
				// The fetch is the one the set-up dialog shows. It runs only
				// when it is exactly what the core builds for its clone, remote
				// and branches: the clone's hooks off, no tags, no submodules,
				// and only that remote's own tracking refs written.
				if (const auto rebuilt = core::make_worktree_fetch_command(aCommand.Directory, aCommand.Remote, aCommand.Branches, aCommand.PullRequest); !rebuilt || *rebuilt != aCommand) {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				return expect_success(launch(aCommand.Directory, aCommand.Arguments, { }, 1024U * 1024U, Deadlines.Transfer, aStop, true));
			}

			auto add_worktree(const core::worktree_add_command& aCommand, std::stop_token aStop) -> author_git_result<void> override
			{
				// Likewise the one `worktree add`: a new folder on the pull
				// request's branch, the clone's hooks off, nothing forced and
				// no existing branch reset.
				if (const auto rebuilt = core::make_worktree_add_command(aCommand.Directory, aCommand.Path, aCommand.Branch, aCommand.Remote, aCommand.Create, aCommand.Start);
					!rebuilt || *rebuilt != aCommand) {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				return expect_success(launch(aCommand.Directory, aCommand.Arguments, { }, 1024U * 1024U, Deadlines.Transfer, aStop, true));
			}

			auto fast_forward(const core::worktree_fast_forward_command& aCommand, std::stop_token aStop) -> author_git_result<void> override
			{
				// [[BPR-2633]]. The one `merge --ff-only` Fetch and Update
				// shows: no hook, no autostash, no merge commit. Git itself
				// refuses a move that is not a fast-forward and any file it
				// would overwrite.
				if (const auto rebuilt = core::make_worktree_fast_forward_command(aCommand.Directory, aCommand.Target); !rebuilt || *rebuilt != aCommand) {
					return std::unexpected{ failure(author_git_failure::malformed) };
				}
				return expect_success(launch(aCommand.Directory, aCommand.Arguments, { }, 1024U * 1024U, Deadlines.Transfer, aStop, true));
			}

			/// [[BPR-2510]]. Reads only: no lock, no fsmonitor, no hook.
			auto list_worktrees(const std::string& aClone, std::stop_token aStop) -> author_git_result<std::vector<core::listed_worktree>> override
			{
				auto run = launch(aClone, read_flags(core::worktree_list_arguments()), { }, 1024U * 1024U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				auto parsed = core::parse_worktree_list(std::string_view{ run->Output.constData(), static_cast<std::size_t>(run->Output.size()) });
				if (!parsed) {
					return std::unexpected{ failure(author_git_failure::malformed, *run) };
				}
				return std::move(*parsed);
			}

			auto branch_upstreams(const std::string& aClone, std::stop_token aStop) -> author_git_result<std::vector<core::local_branch_upstream>> override
			{
				auto run = launch(aClone, read_flags({ "for-each-ref", "--format=" + std::string{ core::branch_upstream_format }, "refs/heads" }), { }, 4U * 1024U * 1024U, Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				auto parsed = core::parse_branch_upstreams(std::string_view{ run->Output.constData(), static_cast<std::size_t>(run->Output.size()) });
				if (!parsed) {
					return std::unexpected{ failure(author_git_failure::malformed, *run) };
				}
				return std::move(*parsed);
			}

			/// [[BPR-2068]]. Every branch and tag, for a change run's record.
			auto refs(const std::string& aWorktree, std::stop_token aStop) -> author_git_result<std::vector<core::worktree_ref>> override
			{
				// [[BPR-2664]]. The stash with them, and room for a repository
				// with many tags: the record keeps a digest past its own bound.
				auto run = launch(aWorktree, read_flags({ "for-each-ref", "--format=" + std::string{ core::worktree_ref_format }, "refs/heads", "refs/tags", std::string{ core::stash_ref } }), { }, 32U * 1024U * 1024U,
								  Deadlines.Read, aStop);
				if (!run) {
					return std::unexpected{ run.error() };
				}
				if (run->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *run) };
				}
				auto parsed = core::parse_worktree_refs(std::string_view{ run->Output.constData(), static_cast<std::size_t>(run->Output.size()) });
				if (!parsed) {
					return std::unexpected{ failure(author_git_failure::bounds, *run) };
				}
				return std::move(*parsed);
			}

		private:
			/// Reads take no optional lock and run no fsmonitor, and a path is
			/// that path, never a pattern or magic.
			[[nodiscard]] static auto read_flags(std::vector<std::string> aArguments) -> std::vector<std::string>
			{
				aArguments.insert(aArguments.begin(), { "--no-optional-locks", "--literal-pathspecs", "-c", "core.fsmonitor=false", "-c", "core.quotepath=false" });
				return aArguments;
			}

			[[nodiscard]] static auto split_nul(const QByteArray& aOutput) -> std::vector<std::string>
			{
				auto fields = std::vector<std::string>{ };
				for (const auto& field : aOutput.split('\0')) {
					fields.push_back(field.toStdString());
				}
				if (!fields.empty() && fields.back().empty()) {
					fields.pop_back();
				}
				return fields;
			}

			[[nodiscard]] static auto expect_success(author_git_result<run_output> aRun) -> author_git_result<void>
			{
				if (!aRun) {
					return std::unexpected{ aRun.error() };
				}
				if (aRun->ExitCode != 0) {
					return std::unexpected{ failure(author_git_failure::failed, *aRun) };
				}
				return { };
			}

			/// One bounded, stoppable launch of the author's Git in `aDirectory`.
			/// With `aCut`, output past `aMaximum` is cut instead of refused.
			[[nodiscard]] auto launch(const std::string& aDirectory, const std::vector<std::string>& aArguments, const QByteArray& aInput, const std::uint64_t aMaximum,
									  const std::chrono::milliseconds aDeadline, std::stop_token aStop, const bool aCut = false) const -> author_git_result<run_output>
			{
				if (Git.empty() || aDirectory.empty() || aStop.stop_requested()) {
					return std::unexpected{ failure(aStop.stop_requested() ? author_git_failure::cancelled : author_git_failure::unavailable) };
				}
				auto arguments = QStringList{ QStringLiteral("-C"), qt(aDirectory) };
				for (const auto& argument : aArguments) {
					arguments.push_back(qt(argument));
				}
				QProcess process;
#if defined(Q_OS_WIN)
				process.setProgram(QString::fromStdU16String(Git.u16string()));
#else
				process.setProgram(QString::fromStdString(Git.string()));
#endif
				process.setArguments(arguments);
				process.setProcessEnvironment(author_environment());
				process.setProcessChannelMode(QProcess::SeparateChannels);
				if (aInput.isNull()) {
					process.setStandardInputFile(QProcess::nullDevice());
				}
#if defined(Q_OS_WIN)
				// [[BPR-2603]]. The review runner's two Windows rules, shared
				// through the platform target: Git inherits its three standard
				// handles and nothing else, and is created inside a kill-on-close
				// job, so a stop or a deadline ends Git and everything it started
				// (hooks, a credential helper, ssh), and so does this launch's
				// end. No console window opens, and Git is its own process group,
				// the counterparts of the new session a Unix launch starts. The
				// author's environment (their home, Git Credential Manager) is
				// the application's, as on Unix.
				bpr::platform::windows_kill_on_close_job                    job;
				bpr::platform::windows_standard_handles::launch_restriction inheritance;
				if (!job.create()) {
					return std::unexpected{ failure(author_git_failure::start) };
				}
				inheritance.place_in_job(job.native());
				process.setCreateProcessArgumentsModifier([&inheritance](QProcess::CreateProcessArguments* const aArguments) {
					aArguments->flags |= CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP;
					inheritance.apply(aArguments->startupInfo, aArguments->flags, aArguments->inheritHandles);
				});
				const auto killTree = [&job](QProcess& aChild, const qint64 aGroup) {
					job.terminate();
					process_support::kill_process_tree(aChild, aGroup);
				};
#else
				process.setChildProcessModifier([] { bpr::platform::unix_descriptor_sweep::bound(); });
				process.setUnixProcessParameters(QProcess::UnixProcessFlag::CloseFileDescriptors | QProcess::UnixProcessFlag::DisableCoreDumps | QProcess::UnixProcessFlag::ResetSignalHandlers
												 | QProcess::UnixProcessFlag::CreateNewSession);
#endif
				process.start();
				if (!process.waitForStarted(static_cast<int>(std::min<std::int64_t>(aDeadline.count(), 30'000)))) {
					return std::unexpected{ failure(author_git_failure::start) };
				}
#if defined(Q_OS_WIN)
				// A list that could not be built never gets here: process
				// creation refused the start. A child created outside the
				// restriction or the job all the same must not run.
				if (!inheritance.placed_in_job() || (process.state() != QProcess::NotRunning && !job.holds(process.processId()))) {
					job.terminate();
					process.kill();
					process.waitForFinished(1'000);
					return std::unexpected{ failure(author_git_failure::start) };
				}
#endif
				if (!aInput.isNull()) {
					process.write(aInput);
					process.closeWriteChannel();
				}
				const auto deadline = process_support::supervision_clock::now() + aDeadline;
				auto       out      = run_output{ };
				auto       stopped  = std::optional<author_git_failure>{ };
				auto       cut      = false;
				while (process.state() != QProcess::NotRunning) {
					process.waitForReadyRead(50);
					out.Output += process.readAllStandardOutput();
					out.Error += process.readAllStandardError();
					if (out.Error.size() > static_cast<qsizetype>(application::maximum_author_git_message_bytes)) {
						out.Error.truncate(static_cast<qsizetype>(application::maximum_author_git_message_bytes));
					}
					if (static_cast<std::uint64_t>(out.Output.size()) > aMaximum) {
						if (!aCut) {
							stopped = author_git_failure::bounds;
							break;
						}
						out.Output.truncate(static_cast<qsizetype>(aMaximum));
						cut = true;
					}
					if (aStop.stop_requested()) {
						stopped = author_git_failure::cancelled;
						break;
					}
					if (process_support::supervision_clock::now() >= deadline) {
						stopped = author_git_failure::timeout;
						break;
					}
				}
				if (stopped) {
					const auto group = process_support::resolve_process_group(process, 0);
#if defined(Q_OS_WIN)
					const auto reaped = process_support::kill_process_group_and_reap(process, group, std::chrono::milliseconds{ 5'000 }, killTree);
#else
					const auto reaped = process_support::kill_process_group_and_reap(process, group, std::chrono::milliseconds{ 5'000 });
#endif
					if (!reaped) {
						process.kill();
						process.waitForFinished(1'000);
					}
					out.ExitCode = -1;
					return std::unexpected{ failure(*stopped, out) };
				}
				out.Output += process.readAllStandardOutput();
				out.Error += process.readAllStandardError();
				if (static_cast<std::uint64_t>(out.Output.size()) > aMaximum) {
					if (!aCut) {
						return std::unexpected{ failure(author_git_failure::bounds) };
					}
					out.Output.truncate(static_cast<qsizetype>(aMaximum));
				}
				out.ExitCode = process.exitStatus() == QProcess::NormalExit ? process.exitCode() : -1;
				if (cut && out.ExitCode != 0) {
					// Git may stop on a closed pipe after a cut; the cut output stands.
					out.ExitCode = -2;
				}
				return out;
			}

			std::filesystem::path Git;
			author_git_deadlines  Deadlines;
		};

		[[nodiscard]] auto status_letter(const char aLetter) -> std::optional<core::local_file_status>
		{
			switch (aLetter) {
			case 'M': return core::local_file_status::modified;
			case 'A': return core::local_file_status::added;
			case 'D': return core::local_file_status::deleted;
			case 'R': return core::local_file_status::renamed;
			case 'C': return core::local_file_status::added;
			case 'T': return core::local_file_status::type_changed;
			case 'U': return core::local_file_status::unmerged;
			default:  return std::nullopt;
			}
		}

		/// The text after the `aCount`th space of a record.
		[[nodiscard]] auto after_fields(const std::string_view aRecord, const std::size_t aCount) -> std::optional<std::string_view>
		{
			auto position = std::size_t{ 0 };
			for (std::size_t field = 0U; field < aCount; ++field) {
				position = aRecord.find(' ', position);
				if (position == std::string_view::npos) {
					return std::nullopt;
				}
				++position;
			}
			return aRecord.substr(position);
		}

#if defined(Q_OS_WIN)
		// [[BPR-2603]]. The worktree file port on Windows. The same rules as
		// the Unix walk, built the way the workspace adapter's Windows reader
		// opens a chosen root (local_workspace_source.cpp): the root may be
		// reached through links; beneath it, every component is opened with
		// `FILE_FLAG_OPEN_REPARSE_POINT` and refused when it is a reparse
		// point (a symbolic link, a junction, a mount point) or not a
		// directory. Each directory on the way stays open without delete
		// sharing until the call ends, so none can be renamed or replaced
		// while it runs, and the next component is opened by the held
		// directory's own `\\?\` path, past Win32 path rewriting and
		// `MAX_PATH`. A file with a second hard link is not a regular file
		// here. A component Windows would reinterpret (a device name such as
		// `CON` or `aux.c`, a stream colon, a backslash, a trailing dot or
		// space) is outside and never opened.
		class owned_handle final
		{
		public:
			owned_handle() noexcept = default;
			explicit owned_handle(const HANDLE aValue) noexcept
				: Value{ aValue }
			{
			}
			owned_handle(const owned_handle&)                    = delete;
			auto operator=(const owned_handle&) -> owned_handle& = delete;
			owned_handle(owned_handle&& aOther) noexcept
				: Value{ std::exchange(aOther.Value, INVALID_HANDLE_VALUE) }
			{
			}
			auto operator=(owned_handle&& aOther) noexcept -> owned_handle&
			{
				if (this != &aOther) {
					reset();
					Value = std::exchange(aOther.Value, INVALID_HANDLE_VALUE);
				}
				return *this;
			}
			~owned_handle() { reset(); }

			[[nodiscard]] auto get() const noexcept -> HANDLE { return Value; }
			[[nodiscard]] auto valid() const noexcept -> bool { return Value != INVALID_HANDLE_VALUE && Value != nullptr; }

			void reset() noexcept
			{
				if (valid()) {
					static_cast<void>(::CloseHandle(Value));
				}
				Value = INVALID_HANDLE_VALUE;
			}

		private:
			HANDLE Value = INVALID_HANDLE_VALUE;
		};

		[[nodiscard]] auto wide(const std::string_view aText) -> std::optional<std::wstring>
		{
			if (aText.empty() || aText.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
				return std::nullopt;
			}
			const auto length = ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, aText.data(), static_cast<int>(aText.size()), nullptr, 0);
			if (length <= 0) {
				return std::nullopt;
			}
			auto text = std::wstring(static_cast<std::size_t>(length), L'\0');
			if (::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, aText.data(), static_cast<int>(aText.size()), text.data(), length) != length) {
				return std::nullopt;
			}
			return text;
		}

		/// The `\\?\` path of an open directory.
		[[nodiscard]] auto final_path(const HANDLE aHandle) -> std::optional<std::wstring>
		{
			auto buffer = std::wstring(512, L'\0');
			for (;;) {
				const auto length = ::GetFinalPathNameByHandleW(aHandle, buffer.data(), static_cast<DWORD>(buffer.size()), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
				if (length == 0) {
					return std::nullopt;
				}
				if (length < buffer.size()) {
					buffer.resize(length);
					return buffer;
				}
				buffer.resize(static_cast<std::size_t>(length) + 1U);
			}
		}

		struct object_facts
		{
			bool          Reparse   = false;
			bool          Directory = false;
			DWORD         Links     = 0U;
			std::uint64_t Size      = 0U;

			[[nodiscard]] auto regular() const noexcept -> bool { return !Reparse && !Directory && Links == 1U; }
		};

		[[nodiscard]] auto facts_of(const HANDLE aHandle) -> std::optional<object_facts>
		{
			FILE_ATTRIBUTE_TAG_INFO tag{ };
			FILE_STANDARD_INFO      standard{ };
			if (::GetFileInformationByHandleEx(aHandle, FileAttributeTagInfo, &tag, sizeof(tag)) == 0
				|| ::GetFileInformationByHandleEx(aHandle, FileStandardInfo, &standard, sizeof(standard)) == 0) {
				return std::nullopt;
			}
			return object_facts{ .Reparse   = (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0U,
								 .Directory = (tag.FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0U,
								 .Links     = standard.NumberOfLinks,
								 .Size      = standard.EndOfFile.QuadPart < 0 ? 0U : static_cast<std::uint64_t>(standard.EndOfFile.QuadPart) };
		}

		/// A directory held without delete sharing, so it cannot be renamed
		/// or replaced while it is open.
		[[nodiscard]] auto open_directory(const std::wstring& aPath, const bool aNoFollow) -> owned_handle
		{
			return owned_handle{ ::CreateFileW(aPath.c_str(), FILE_LIST_DIRECTORY | FILE_READ_ATTRIBUTES | SYNCHRONIZE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
											   FILE_FLAG_BACKUP_SEMANTICS | (aNoFollow ? FILE_FLAG_OPEN_REPARSE_POINT : 0U), nullptr) };
		}

		[[nodiscard]] auto absent(const DWORD aError) noexcept -> bool { return aError == ERROR_FILE_NOT_FOUND || aError == ERROR_PATH_NOT_FOUND; }

		struct opened_parent
		{
			std::vector<owned_handle> Held;
			std::wstring              Path;
			std::wstring              Leaf;

			[[nodiscard]] auto child(const std::wstring& aName) const -> std::wstring { return Path + L"\\" + aName; }
			[[nodiscard]] auto leaf() const -> std::wstring { return child(Leaf); }
		};

		/// Walks a relative path from the root without following any link.
		/// \returns The held directories and the last component.
		[[nodiscard]] auto open_parent(const std::string& aRoot, const std::string& aPath, const bool aMake = false) -> std::expected<opened_parent, application::worktree_file_failure>
		{
			if (aPath.empty() || aPath.front() == '/' || aPath.find('\0') != std::string::npos || aPath.find('\\') != std::string::npos) {
				return std::unexpected{ application::worktree_file_failure::outside };
			}
			auto parts = std::vector<std::wstring>{ };
			for (const auto part : std::views::split(std::string_view{ aPath }, '/')) {
				const auto name = std::string_view{ part.begin(), part.end() };
				if (name.empty() || name == "." || name == "..") {
					return std::unexpected{ application::worktree_file_failure::outside };
				}
				const auto portability = core::path_portability(name);
				auto       text        = wide(name);
				if (portability.WindowsReservedName || portability.WindowsForbiddenCharacter || portability.TrailingDotOrSpace || !text) {
					return std::unexpected{ application::worktree_file_failure::outside };
				}
				parts.push_back(std::move(*text));
			}
			const auto root = wide(aRoot);
			if (!root) {
				return std::unexpected{ application::worktree_file_failure::missing };
			}
			// The root may be reached through links; nothing beneath it is.
			auto opened = opened_parent{ };
			auto first  = open_directory(*root, false);
			auto path   = first.valid() ? final_path(first.get()) : std::nullopt;
			if (!path) {
				return std::unexpected{ application::worktree_file_failure::missing };
			}
			opened.Held.push_back(std::move(first));
			opened.Path = std::move(*path);
			for (std::size_t index = 0U; index + 1U < parts.size(); ++index) {
				auto next      = opened.child(parts[index]);
				auto directory = open_directory(next, true);
				// [[BPR-2068]]. Restoring a deleted file makes the folders the
				// run removed with it, each a new folder, never through a link.
				if (!directory.valid() && aMake && absent(::GetLastError()) && ::CreateDirectoryW(next.c_str(), nullptr) != 0) {
					directory = open_directory(next, true);
				}
				if (!directory.valid()) {
					return std::unexpected{ application::worktree_file_failure::missing };
				}
				const auto facts = facts_of(directory.get());
				if (!facts || facts->Reparse || !facts->Directory) {
					return std::unexpected{ application::worktree_file_failure::link };
				}
				opened.Held.push_back(std::move(directory));
				opened.Path = std::move(next);
			}
			opened.Leaf = std::move(parts.back());
			return opened;
		}

		/// The last component itself, never what it points at, opened after a
		/// scanner's or indexer's brief hold. `aShare` is what others may do
		/// while it is open.
		struct held_file
		{
			owned_handle                Handle;
			std::optional<object_facts> Facts;
			DWORD                       Error = ERROR_SUCCESS;
		};

		[[nodiscard]] auto hold(const opened_parent& aParent, const DWORD aAccess, const DWORD aShare) -> held_file
		{
			const auto path = aParent.leaf();
			auto       held = held_file{ };
			held.Error      = bpr::platform::retry_while_held(bpr::platform::held_errors::sharing_and_lock, [&] {
				held.Handle = owned_handle{ ::CreateFileW(path.c_str(), aAccess, aShare, nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr) };
				return held.Handle.valid() ? DWORD{ ERROR_SUCCESS } : ::GetLastError();
			});
			if (held.Handle.valid()) {
				held.Facts = facts_of(held.Handle.get());
			}
			return held;
		}

		[[nodiscard]] auto read_all(const HANDLE aFile, const std::uint64_t aMaximum, std::vector<std::uint8_t>& aBytes) -> bool
		{
			auto buffer = std::array<std::uint8_t, 65536>{ };
			while (true) {
				DWORD count = 0U;
				if (::ReadFile(aFile, buffer.data(), static_cast<DWORD>(buffer.size()), &count, nullptr) == 0) {
					return false;
				}
				if (count == 0U) {
					return true;
				}
				aBytes.insert(aBytes.end(), buffer.begin(), buffer.begin() + count);
				if (aBytes.size() > aMaximum) {
					return false;
				}
			}
		}

		/// A complete new file beside the place: created new, written in
		/// full and flushed, or removed.
		[[nodiscard]] auto write_new(const std::wstring& aPath, const std::vector<std::uint8_t>& aBytes) -> bool
		{
			static_cast<void>(::DeleteFileW(aPath.c_str()));
			auto created = owned_handle{ ::CreateFileW(aPath.c_str(), GENERIC_WRITE, 0U, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT, nullptr) };
			if (!created.valid()) {
				return false;
			}
			auto written = std::size_t{ 0 };
			while (written < aBytes.size()) {
				const auto chunk = static_cast<DWORD>(std::min<std::size_t>(aBytes.size() - written, std::size_t{ 1 } << 20U));
				DWORD      count = 0U;
				if (::WriteFile(created.get(), aBytes.data() + written, chunk, &count, nullptr) == 0 || count == 0U) {
					break;
				}
				written += count;
			}
			const auto complete = written == aBytes.size() && ::FlushFileBuffers(created.get()) != 0;
			created.reset();
			if (!complete) {
				static_cast<void>(::DeleteFileW(aPath.c_str()));
			}
			return complete;
		}

		/// Moves the new file into its place in one rename: over the old file
		/// with `aReplace`, otherwise only when nothing is there.
		[[nodiscard]] auto move_into_place(const std::wstring& aFrom, const std::wstring& aTo, const bool aReplace) -> DWORD
		{
			const auto flags = static_cast<DWORD>(MOVEFILE_WRITE_THROUGH) | (aReplace ? static_cast<DWORD>(MOVEFILE_REPLACE_EXISTING) : DWORD{ 0U });
			return bpr::platform::retry_while_held(aReplace ? bpr::platform::held_errors::sharing_lock_and_access_denied : bpr::platform::held_errors::sharing_and_lock,
												   [&] { return ::MoveFileExW(aFrom.c_str(), aTo.c_str(), flags) != 0 ? DWORD{ ERROR_SUCCESS } : ::GetLastError(); });
		}
#else
		/// Walks a relative path from the root without following any link.
		/// \returns The parent directory's descriptor and the last component.
		[[nodiscard]] auto open_parent(const std::string& aRoot, const std::string& aPath, std::string& aLeaf, const bool aMake = false) -> std::expected<int, application::worktree_file_failure>
		{
			if (aPath.empty() || aPath.front() == '/' || aPath.find('\0') != std::string::npos) {
				return std::unexpected{ application::worktree_file_failure::outside };
			}
			auto directory = ::open(aRoot.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
			if (directory < 0) {
				return std::unexpected{ application::worktree_file_failure::missing };
			}
			auto rest = std::string_view{ aPath };
			while (true) {
				const auto slash = rest.find('/');
				const auto part  = std::string{ rest.substr(0U, slash) };
				if (part.empty() || part == "." || part == "..") {
					::close(directory);
					return std::unexpected{ application::worktree_file_failure::outside };
				}
				if (slash == std::string_view::npos) {
					aLeaf = part;
					return directory;
				}
				auto next = ::openat(directory, part.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
				// [[BPR-2068]]. Restoring a deleted file makes the folders the
				// run removed with it, each a new folder, never through a link.
				if (next < 0 && errno == ENOENT && aMake && ::mkdirat(directory, part.c_str(), 0777) == 0) {
					next = ::openat(directory, part.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
				}
				const auto opened = next < 0 ? errno : 0;
				::close(directory);
				if (next < 0) {
					return std::unexpected{ opened == ELOOP || opened == ENOTDIR ? application::worktree_file_failure::link : application::worktree_file_failure::missing };
				}
				directory = next;
				rest.remove_prefix(slash + 1U);
			}
		}

		[[nodiscard]] auto read_all(const int aFile, const std::uint64_t aMaximum, std::vector<std::uint8_t>& aBytes) -> bool
		{
			auto buffer = std::array<std::uint8_t, 65536>{ };
			while (true) {
				const auto count = ::read(aFile, buffer.data(), buffer.size());
				if (count < 0) {
					if (errno == EINTR) {
						continue;
					}
					return false;
				}
				if (count == 0) {
					return true;
				}
				aBytes.insert(aBytes.end(), buffer.begin(), buffer.begin() + count);
				if (aBytes.size() > aMaximum) {
					return false;
				}
			}
		}
#endif

		class worktree_files final : public application::worktree_file_port
		{
		public:
			auto read(const std::string& aRoot, const std::string& aPath, const std::uint64_t aMaximum) -> std::expected<application::worktree_file, application::worktree_file_failure> override
			{
#if !defined(Q_OS_WIN)
				auto leaf   = std::string{ };
				auto parent = open_parent(aRoot, aPath, leaf);
				auto file   = application::worktree_file{ };
				if (!parent) {
					if (parent.error() == application::worktree_file_failure::missing) {
						file.Inside = true;
						return file;
					}
					return std::unexpected{ parent.error() };
				}
				file.Inside = true;
				struct stat facts{ };
				if (::fstatat(*parent, leaf.c_str(), &facts, AT_SYMLINK_NOFOLLOW) != 0) {
					::close(*parent);
					return file;
				}
				file.Exists  = true;
				file.Link    = S_ISLNK(facts.st_mode);
				file.Regular = S_ISREG(facts.st_mode);
				if (!file.Regular) {
					::close(*parent);
					return file;
				}
				if (static_cast<std::uint64_t>(facts.st_size) > aMaximum) {
					::close(*parent);
					return std::unexpected{ application::worktree_file_failure::too_large };
				}
				const auto opened = ::openat(*parent, leaf.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
				::close(*parent);
				if (opened < 0 || !read_all(opened, aMaximum, file.Bytes)) {
					if (opened >= 0) {
						::close(opened);
					}
					return std::unexpected{ application::worktree_file_failure::io };
				}
				::close(opened);
				return file;
#else
				auto parent = open_parent(aRoot, aPath);
				auto file   = application::worktree_file{ };
				if (!parent) {
					if (parent.error() == application::worktree_file_failure::missing) {
						file.Inside = true;
						return file;
					}
					return std::unexpected{ parent.error() };
				}
				file.Inside = true;
				auto held   = hold(*parent, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE);
				if (!held.Handle.valid()) {
					if (absent(held.Error)) {
						return file;
					}
					return std::unexpected{ application::worktree_file_failure::io };
				}
				if (!held.Facts) {
					return std::unexpected{ application::worktree_file_failure::io };
				}
				file.Exists  = true;
				file.Link    = held.Facts->Reparse;
				file.Regular = held.Facts->regular();
				if (!file.Regular) {
					return file;
				}
				if (held.Facts->Size > aMaximum) {
					return std::unexpected{ application::worktree_file_failure::too_large };
				}
				if (!read_all(held.Handle.get(), aMaximum, file.Bytes)) {
					return std::unexpected{ application::worktree_file_failure::io };
				}
				return file;
#endif
			}

			auto write(const std::string& aRoot, const std::string& aPath, const std::vector<std::uint8_t>& aExpected, const std::vector<std::uint8_t>& aBytes)
				-> std::expected<void, application::worktree_file_failure> override
			{
#if !defined(Q_OS_WIN)
				auto leaf   = std::string{ };
				auto parent = open_parent(aRoot, aPath, leaf);
				if (!parent) {
					return std::unexpected{ parent.error() };
				}
				const auto  closeParent = [&parent] { ::close(*parent); };
				struct stat facts{ };
				if (::fstatat(*parent, leaf.c_str(), &facts, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISREG(facts.st_mode)) {
					closeParent();
					return std::unexpected{ application::worktree_file_failure::not_a_file };
				}
				// The disk still holds what the editor read or last wrote.
				const auto current = ::openat(*parent, leaf.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
				auto       held    = std::vector<std::uint8_t>{ };
				if (current < 0 || !read_all(current, aExpected.size() + 1U, held)) {
					if (current >= 0) {
						::close(current);
					}
					closeParent();
					return std::unexpected{ application::worktree_file_failure::changed };
				}
				::close(current);
				if (held != aExpected) {
					closeParent();
					return std::unexpected{ application::worktree_file_failure::changed };
				}
				// A complete new file beside it, then one rename: the old or the new, never half.
				const auto temporary = "." + leaf + ".bpr-save";
				::unlinkat(*parent, temporary.c_str(), 0);
				const auto created = ::openat(*parent, temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, facts.st_mode & 07777);
				if (created < 0) {
					closeParent();
					return std::unexpected{ application::worktree_file_failure::io };
				}
				auto written = std::size_t{ 0 };
				while (written < aBytes.size()) {
					const auto count = ::write(created, aBytes.data() + written, aBytes.size() - written);
					if (count < 0 && errno == EINTR) {
						continue;
					}
					if (count <= 0) {
						break;
					}
					written += static_cast<std::size_t>(count);
				}
				const auto complete = written == aBytes.size() && ::fchmod(created, facts.st_mode & 07777) == 0 && ::fsync(created) == 0;
				::close(created);
				if (!complete || ::renameat(*parent, temporary.c_str(), *parent, leaf.c_str()) != 0) {
					::unlinkat(*parent, temporary.c_str(), 0);
					closeParent();
					return std::unexpected{ application::worktree_file_failure::io };
				}
				closeParent();
				return { };
#else
				auto parent = open_parent(aRoot, aPath);
				if (!parent) {
					return std::unexpected{ parent.error() };
				}
				{
					// The disk still holds what the editor read or last wrote;
					// nobody writes it while it is compared.
					auto current = hold(*parent, GENERIC_READ, FILE_SHARE_READ);
					if (!current.Handle.valid() && absent(current.Error)) {
						return std::unexpected{ application::worktree_file_failure::not_a_file };
					}
					if (!current.Handle.valid()) {
						return std::unexpected{ application::worktree_file_failure::changed };
					}
					if (!current.Facts || !current.Facts->regular()) {
						return std::unexpected{ application::worktree_file_failure::not_a_file };
					}
					auto held = std::vector<std::uint8_t>{ };
					if (!read_all(current.Handle.get(), aExpected.size() + 1U, held) || held != aExpected) {
						return std::unexpected{ application::worktree_file_failure::changed };
					}
				}
				// A complete new file beside it, then one rename: the old or the new, never half.
				const auto temporary = parent->child(L"." + parent->Leaf + L".bpr-save");
				if (!write_new(temporary, aBytes)) {
					return std::unexpected{ application::worktree_file_failure::io };
				}
				if (move_into_place(temporary, parent->leaf(), true) != ERROR_SUCCESS) {
					static_cast<void>(::DeleteFileW(temporary.c_str()));
					return std::unexpected{ application::worktree_file_failure::io };
				}
				return { };
#endif
			}

			/// [[BPR-2068]]. A complete new file beside the place, then a link
			/// into it that fails when anything is there: never half a file,
			/// never over one.
			auto create(const std::string& aRoot, const std::string& aPath, const std::vector<std::uint8_t>& aBytes) -> std::expected<void, application::worktree_file_failure> override
			{
#if !defined(Q_OS_WIN)
				auto leaf   = std::string{ };
				auto parent = open_parent(aRoot, aPath, leaf, true);
				if (!parent) {
					return std::unexpected{ parent.error() };
				}
				const auto  closeParent = [&parent] { ::close(*parent); };
				struct stat facts{ };
				if (::fstatat(*parent, leaf.c_str(), &facts, AT_SYMLINK_NOFOLLOW) == 0) {
					closeParent();
					return std::unexpected{ application::worktree_file_failure::changed };
				}
				const auto temporary = "." + leaf + ".bpr-restore";
				::unlinkat(*parent, temporary.c_str(), 0);
				const auto created = ::openat(*parent, temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0666);
				if (created < 0) {
					closeParent();
					return std::unexpected{ application::worktree_file_failure::io };
				}
				auto written = std::size_t{ 0 };
				while (written < aBytes.size()) {
					const auto count = ::write(created, aBytes.data() + written, aBytes.size() - written);
					if (count < 0 && errno == EINTR) {
						continue;
					}
					if (count <= 0) {
						break;
					}
					written += static_cast<std::size_t>(count);
				}
				const auto complete = written == aBytes.size() && ::fsync(created) == 0;
				::close(created);
				const auto linked = complete && ::linkat(*parent, temporary.c_str(), *parent, leaf.c_str(), 0) == 0;
				const auto taken  = !linked && errno == EEXIST;
				::unlinkat(*parent, temporary.c_str(), 0);
				closeParent();
				if (!linked) {
					return std::unexpected{ taken ? application::worktree_file_failure::changed : application::worktree_file_failure::io };
				}
				return { };
#else
				auto parent = open_parent(aRoot, aPath, true);
				if (!parent) {
					return std::unexpected{ parent.error() };
				}
				if (const auto there = hold(*parent, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE); there.Handle.valid() || !absent(there.Error)) {
					return std::unexpected{ application::worktree_file_failure::changed };
				}
				// The rename refuses a name that is taken, as the Unix link does.
				const auto temporary = parent->child(L"." + parent->Leaf + L".bpr-restore");
				if (!write_new(temporary, aBytes)) {
					return std::unexpected{ application::worktree_file_failure::io };
				}
				const auto moved = move_into_place(temporary, parent->leaf(), false);
				if (moved != ERROR_SUCCESS) {
					static_cast<void>(::DeleteFileW(temporary.c_str()));
					return std::unexpected{ moved == ERROR_ALREADY_EXISTS || moved == ERROR_FILE_EXISTS ? application::worktree_file_failure::changed : application::worktree_file_failure::io };
				}
				return { };
#endif
			}

			/// [[BPR-2068]]. Removes a regular file only while it holds `aExpected`.
			auto remove(const std::string& aRoot, const std::string& aPath, const std::vector<std::uint8_t>& aExpected) -> std::expected<void, application::worktree_file_failure> override
			{
#if !defined(Q_OS_WIN)
				auto leaf   = std::string{ };
				auto parent = open_parent(aRoot, aPath, leaf);
				if (!parent) {
					return std::unexpected{ parent.error() == application::worktree_file_failure::missing ? application::worktree_file_failure::changed : parent.error() };
				}
				const auto  closeParent = [&parent] { ::close(*parent); };
				struct stat facts{ };
				if (::fstatat(*parent, leaf.c_str(), &facts, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISREG(facts.st_mode)) {
					closeParent();
					return std::unexpected{ application::worktree_file_failure::changed };
				}
				const auto current = ::openat(*parent, leaf.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
				auto       held    = std::vector<std::uint8_t>{ };
				const auto read    = current >= 0 && read_all(current, aExpected.size() + 1U, held);
				if (current >= 0) {
					::close(current);
				}
				if (!read || held != aExpected) {
					closeParent();
					return std::unexpected{ application::worktree_file_failure::changed };
				}
				const auto removed = ::unlinkat(*parent, leaf.c_str(), 0) == 0;
				closeParent();
				if (!removed) {
					return std::unexpected{ application::worktree_file_failure::io };
				}
				return { };
#else
				auto parent = open_parent(aRoot, aPath);
				if (!parent) {
					return std::unexpected{ parent.error() == application::worktree_file_failure::missing ? application::worktree_file_failure::changed : parent.error() };
				}
				// Compared and removed through one handle that keeps writers
				// out: the file removed is the file compared.
				auto current = hold(*parent, GENERIC_READ | DELETE, FILE_SHARE_READ);
				if (!current.Handle.valid() || !current.Facts || !current.Facts->regular()) {
					return std::unexpected{ application::worktree_file_failure::changed };
				}
				auto held = std::vector<std::uint8_t>{ };
				if (!read_all(current.Handle.get(), aExpected.size() + 1U, held) || held != aExpected) {
					return std::unexpected{ application::worktree_file_failure::changed };
				}
				// Its one member, DeleteFile, is also a Windows macro's name.
				auto disposition = FILE_DISPOSITION_INFO{ TRUE };
				if (::SetFileInformationByHandle(current.Handle.get(), FileDispositionInfo, &disposition, sizeof(disposition)) == 0) {
					return std::unexpected{ application::worktree_file_failure::io };
				}
				return { };
#endif
			}
		};
	}

	auto make_installed_author_git(std::filesystem::path aGitExecutable, const author_git_deadlines aDeadlines) -> std::unique_ptr<application::author_git_port>
	{
		return std::make_unique<installed_author_git>(std::move(aGitExecutable), aDeadlines);
	}

	auto make_worktree_files() -> std::unique_ptr<application::worktree_file_port>
	{
		return std::make_unique<worktree_files>();
	}

	auto parse_author_status(const std::string_view aOutput) -> std::optional<core::local_worktree_status>
	{
		auto status  = core::local_worktree_status{ };
		auto records = std::vector<std::string_view>{ };
		for (auto rest = aOutput; !rest.empty();) {
			const auto end = rest.find('\0');
			records.push_back(rest.substr(0U, end));
			if (end == std::string_view::npos) {
				break;
			}
			rest.remove_prefix(end + 1U);
		}
		for (std::size_t index = 0U; index < records.size(); ++index) {
			const auto record = records[index];
			if (record.empty()) {
				continue;
			}
			if (record.starts_with("# branch.oid ")) {
				const auto oid = record.substr(13U);
				if (oid != "(initial)") {
					const auto parsed = core::parse_git_commit_oid(oid);
					if (!parsed) {
						return std::nullopt;
					}
					status.Head = *parsed;
				}
				continue;
			}
			if (record.starts_with("# branch.head ")) {
				const auto head = record.substr(14U);
				status.Branch   = head == "(detached)" ? std::string{ } : std::string{ head };
				continue;
			}
			if (record.starts_with("# ") || record.starts_with("! ")) {
				continue;
			}
			if (record.starts_with("? ")) {
				status.Unstaged.push_back({ .Path = std::string{ record.substr(2U) }, .Status = core::local_file_status::untracked });
				continue;
			}
			const auto kind = record.front();
			if ((kind != '1' && kind != '2' && kind != 'u') || record.size() < 4U) {
				return std::nullopt;
			}
			const auto path = after_fields(record, kind == '1' ? 8U : kind == '2' ? 9U
																				  : 10U);
			if (!path) {
				return std::nullopt;
			}
			auto original = std::string{ };
			if (kind == '2') {
				if (index + 1U >= records.size()) {
					return std::nullopt;
				}
				original = std::string{ records[++index] };
			}
			if (kind == 'u') {
				status.Unstaged.push_back({ .Path = std::string{ *path }, .Status = core::local_file_status::unmerged });
				continue;
			}
			const auto staged   = status_letter(record[2]);
			const auto unstaged = status_letter(record[3]);
			if (staged) {
				status.Staged.push_back({ .Path = std::string{ *path }, .Original = *staged == core::local_file_status::renamed ? original : std::string{ }, .Status = *staged });
			}
			if (unstaged) {
				status.Unstaged.push_back({ .Path = std::string{ *path }, .Status = *unstaged == core::local_file_status::renamed ? core::local_file_status::modified : *unstaged });
			}
		}
		return status;
	}
}
