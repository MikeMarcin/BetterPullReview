#include "../support/test_expectation.hpp"
#include "bpr/application/git_protocol_v2.hpp"
#include "gh_cli_git_smart_transport.hpp"
#include "github_cli_process_runner.hpp"
#include "github_paged_read.hpp"
#include "github_provider.hpp"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QTextStream>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <random>
#include <semaphore.h>
#include <span>
#include <stop_token>
#include <sys/stat.h>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>
namespace {
	using namespace bpr;
	using namespace bpr::adapters::github;
	using namespace bpr::adapters::github::detail;
	using bpr::tests::expect;
	template <typename Identity>
	[[nodiscard]] constexpr auto opaque(const std::uint8_t aSeed) -> Identity
	{
		std::array<std::uint8_t, 32> bytes{ };
		bytes[0]  = aSeed;
		bytes[31] = static_cast<std::uint8_t>(aSeed ^ 0xA5U);
		return Identity{ bytes };
	}

	template <typename Oid>
	[[nodiscard]] constexpr auto oid(const std::uint8_t aSeed) -> Oid
	{
		std::array<std::uint8_t, 32> bytes{ };
		for (std::size_t index = 0U; index < 20U; ++index) {
			bytes[index] = static_cast<std::uint8_t>(aSeed + static_cast<std::uint8_t>(index));
		}
		return Oid{ core::git_hash_algorithm::sha1, bytes };
	}

	[[nodiscard]] auto cloud_candidate() -> github_host_profile_candidate
	{
		return {
			.Profile         = core::host_profile_id{ 11 },
			.Host            = core::git_host_id{ 21 },
			.Revision        = application::github_profile_revision{ 31 },
			.Server          = application::github_server_contract::github_com_2022_11_28,
			.Authentication  = application::github_authentication_transport::github_cli,
			.Proxy           = application::github_proxy_mode::system,
			.Trust           = application::github_trust_mode::system,
			.Provenance      = github_profile_provenance::builtin,
			.Hostname        = "github.com",
			.RestRoot        = "https://api.github.com",
			.GraphqlRoot     = "https://api.github.com/graphql",
			.CliAccountLogin = "fixture",
		};
	}

	[[nodiscard]] auto smart_context()
		-> application::git_smart_request_context
	{
		const auto baseRef = application::parse_git_base_branch_ref("refs/heads/main");
		expect(baseRef.has_value(), "base-ref");
		return {
			.ApplicationSession = core::application_session_id{ 202U },
			.Authority          = core::pull_request_authority{
				.Profile         = core::host_profile_id{ 11U },
				.ProfileRevision = core::github_profile_revision{ 31U },
				.Host            = core::git_host_id{ 21U },
				.HostAuthority   = opaque<core::host_authority_fingerprint>(1U),
				.Account         = core::github_account_id{ 203U },
				.Viewer          = core::github_viewer_actor_id{ 204U },
				.Repository      = core::repository_id{ 205U },
				.Cache           = opaque<core::repository_cache_scope_id>(2U),
				.PullRequest     = core::pull_request_id{ 206U },
				.Number          = core::pull_request_number{ 17U },
				.Scope           = opaque<core::pull_request_authority_scope_id>(3U),
			},
			.Revision = core::accepted_pull_request_revision{
				.Source = core::pull_request_source_revision{
					.Observation           = opaque<core::epoch_source_observation_id>(9U),
					.Snapshot              = core::provider_snapshot_id{ 301U },
					.IdentityGeneration    = core::github_identity_generation{ 207U },
					.PullRequestGeneration = core::request_generation{ 208U },
				},
				.Origin     = core::pull_request_revision_origin::live,
				.BaseBranch = opaque<core::base_branch_id>(4U),
				.Base       = oid<core::git_commit_oid>(10U),
				.Head       = oid<core::git_commit_oid>(30U),
			},
			.Repository = core::repository_locator{
				.Owner = "octo-org",
				.Name  = "review-repository",
			},
			.BaseRef = *baseRef,
		};
	}

	class recording_pack_sink final : public application::git_pack_stream_sink
	{
	public:
		explicit recording_pack_sink(const core::git_hash_algorithm aFormat)
			: Format{ aFormat }
		{
		}

		[[nodiscard]] auto append(
			const std::span<const std::byte> aInput,
			const std::stop_token            aStop)
			-> application::git_pack_stream_result<void> override
		{
			if (AppendFailure.has_value()) {
				return std::unexpected(*AppendFailure);
			}
			if (aStop.stop_requested()) {
				return std::unexpected(
					application::git_pack_stream_failure::cancelled);
			}
			Received.insert(Received.end(), aInput.begin(), aInput.end());
			return { };
		}

		[[nodiscard]] auto finish(const std::stop_token aStop)
			-> application::git_pack_stream_result<
				application::completed_git_pack_receipt> override
		{
			if (FinishFailure.has_value()) {
				return std::unexpected(*FinishFailure);
			}
			if (aStop.stop_requested()) {
				return std::unexpected(
					application::git_pack_stream_failure::cancelled);
			}
			Finished = true;
			application::git_pack_oid pack{
				.Algorithm = Format,
			};
			pack.Digest.front() = 0x42U;
			auto observed       = pack;
			if (MismatchedReceipt) {
				observed.Digest.front() = 0x43U;
			}
			auto token                  = std::array<std::uint8_t, 32U>{ };
			token.front()               = 0x71U;
			auto spoolIdentity          = application::git_artifact_identity{ };
			spoolIdentity.Bytes.front() = 1U;
			spoolIdentity.Bytes[1U]     = 1U;
			spoolIdentity.Bytes[2U]     = 0x7fU;
			spoolIdentity.Bytes.back()  = 0x51U;
			return application::completed_git_pack_receipt{
				.Operation    = opaque<core::epoch_operation_id>(41U),
				.ExpectedPack = pack,
				.ObservedPack = observed,
				.Spool        = {
					.Role = application::git_artifact_role::
						completed_spool,
					.Identity = spoolIdentity,
					.Bytes    = Received.size(),
				},
				.OpaqueToken = token,
			};
		}

		auto abort() noexcept -> void override
		{
			Aborted = true;
			++AbortCalls;
		}

		core::git_hash_algorithm                            Format;
		std::vector<std::byte>                              Received;
		std::optional<application::git_pack_stream_failure> AppendFailure;
		std::optional<application::git_pack_stream_failure> FinishFailure;
		bool                                                MismatchedReceipt = false;
		bool                                                Finished          = false;
		bool                                                Aborted           = false;
		std::size_t                                         AbortCalls        = 0U;
	};

	/// The course's own Git commands, which no runner under test supervises.
	constexpr int fixture_git_bound_ms = 120000;

	QByteArray git(const std::filesystem::path& aRoot, QStringList aArguments, const QByteArray& aInput = { })
	{
		QProcess            process;
		QProcessEnvironment env;
		for (const auto& pair : std::array<std::pair<const char*, const char*>, 7>{ { { "GIT_CONFIG_NOSYSTEM", "1" }, { "GIT_CONFIG_GLOBAL", "/dev/null" }, { "GIT_ALLOW_PROTOCOL", "" }, { "GIT_AUTHOR_NAME", "Fixture" }, { "GIT_AUTHOR_EMAIL", "fixture@example.invalid" }, { "GIT_COMMITTER_NAME", "Fixture" }, { "GIT_COMMITTER_EMAIL", "fixture@example.invalid" } } }) {
			env.insert(pair.first, pair.second);
		}
		process.setProcessEnvironment(env);
		process.setWorkingDirectory(QString::fromStdString(aRoot.string()));
		process.start("/usr/bin/git", aArguments);
		// Bounded for a hang, not for speed: a loaded host may stall Git for
		// seconds, and CTest's own timeout still ends a course that hangs.
		expect(process.waitForStarted(fixture_git_bound_ms), "fixture local Git starts");
		process.write(aInput);
		process.closeWriteChannel();
		expect(process.waitForFinished(fixture_git_bound_ms) && process.exitCode() == 0, "fixture local Git succeeds");
		return process.readAllStandardOutput().trimmed();
	}
	void write(const std::filesystem::path& aPath, std::string_view aValue)
	{
		std::ofstream file(aPath);
		file << aValue;
		expect(file.good(), "fixture file");
	}
	// A scripted change to the fixture's reported capabilities represents a new executable.
	void change_fixture_gh(const std::filesystem::path& aRoot)
	{
		const auto executable = aRoot / "gh";
		std::filesystem::last_write_time(executable, std::filesystem::last_write_time(executable) + std::chrono::seconds{ 1 });
	}
	/// [[BPR-1370]]. The sandboxed fake may not write a file, but it may post
	/// a named semaphore, so the course counts every gh process it launches.
	void count_launch(const std::filesystem::path& aRoot)
	{
		std::ifstream input{ aRoot / "process-semaphore" };
		std::string   name;
		if (input >> name) {
			if (auto* semaphore = sem_open(name.c_str(), 0); semaphore != SEM_FAILED) {
				sem_post(semaphore);
				sem_close(semaphore);
			}
		}
	}

	[[nodiscard]] auto read_text(const std::filesystem::path& aPath) -> std::optional<std::string>
	{
		std::ifstream input{ aPath, std::ios::binary };
		if (!input) {
			return std::nullopt;
		}
		return std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
	}

	/// [[BPR-1373]]. The fixture's accounts, when `accounts` exists: one
	/// `login id` per line. `active-account` names gh's global active account,
	/// and `keychain-<login>` holds that login's (canary) token, as the keychain
	/// would. Like gh, a launch with `GH_CONFIG_DIR` uses the login its
	/// `hosts.yml` names when that login has a keychain entry, and otherwise
	/// falls back silently to the active account.
	struct fixture_account
	{
		std::string   Login;
		std::uint64_t Id = 0U;
	};

	[[nodiscard]] auto fixture_account_named(const std::filesystem::path& aRoot, const std::string& aLogin) -> std::optional<fixture_account>
	{
		std::ifstream   input{ aRoot / "accounts" };
		fixture_account account;
		while (input >> account.Login >> account.Id) {
			if (account.Login == aLogin) {
				return account;
			}
		}
		return std::nullopt;
	}

	[[nodiscard]] auto pinned_login(const QString& aDirectory) -> std::optional<std::string>
	{
		const auto hosts = read_text(std::filesystem::path{ aDirectory.toStdString() } / "hosts.yml");
		const auto at    = hosts ? hosts->find("\n    user: ") : std::string::npos;
		if (at == std::string::npos) {
			return std::nullopt;
		}
		const auto begin = at + std::string_view{ "\n    user: " }.size();
		return hosts->substr(begin, hosts->find('\n', begin) - begin);
	}

	[[nodiscard]] auto resolved_account(const std::filesystem::path& aRoot) -> std::optional<fixture_account>
	{
		const auto token = QProcessEnvironment::systemEnvironment().value(QStringLiteral("GH_TOKEN")).toStdString();
		if (!token.empty()) {
			for (const auto& entry : std::filesystem::directory_iterator{ aRoot }) {
				const auto filename = entry.path().filename().string();
				if (filename.starts_with("issued-") && read_text(entry.path()) == token) {
					return fixture_account_named(aRoot, filename.substr(7U));
				}
			}
			return std::nullopt;
		}
		auto       login     = read_text(aRoot / "active-account").value_or("");
		const auto directory = QProcessEnvironment::systemEnvironment().value(QStringLiteral("GH_CONFIG_DIR"));
		if (!directory.isEmpty()) {
			if (const auto pinned = pinned_login(directory); pinned && std::filesystem::exists(aRoot / ("keychain-" + *pinned))) {
				login = *pinned;
			}
		}
		if (!std::filesystem::exists(aRoot / ("keychain-" + login))) {
			return std::nullopt;
		}
		return fixture_account_named(aRoot, login);
	}

	/// [[BPR-1373]]. What every launch in account mode must hold, checked in
	/// the child because the sandboxed fake may not write: no token variable,
	/// no keychain canary in any argument or environment value, and, pinned,
	/// an owner-only read-only directory holding only the two files.
	[[nodiscard]] auto account_mode_violation(const std::filesystem::path& aRoot, const QStringList& aArguments) -> int
	{
		auto canaries = std::vector<std::string>{ };
		for (const auto& entry : std::filesystem::directory_iterator{ aRoot }) {
			if (entry.path().filename().string().starts_with("keychain-")) {
				canaries.push_back(read_text(entry.path()).value_or(""));
			}
		}
		const auto carries = [&](const QString& aText) {
			return std::ranges::any_of(canaries, [&](const std::string& aCanary) { return !aCanary.empty() && aText.contains(QString::fromStdString(aCanary)); });
		};
		const auto environment = QProcessEnvironment::systemEnvironment();
		for (const auto& name : environment.keys()) {
			if (name != "GH_TOKEN" && name != "GH_ENTERPRISE_TOKEN" && (name == "GITHUB_TOKEN" || name == "GITHUB_ENTERPRISE_TOKEN" || carries(environment.value(name)))) {
				return 13;
			}
		}
		if (std::ranges::any_of(aArguments, carries)) {
			return 13;
		}
		const auto directory = environment.value(QStringLiteral("GH_CONFIG_DIR"));
		if (directory.isEmpty()) {
			return std::filesystem::exists(aRoot / "require-pin") ? 14 : 0;
		}
		const std::filesystem::path path{ directory.toStdString() };
		struct stat                 status{ };
		if (::lstat(path.c_str(), &status) != 0 || !S_ISDIR(status.st_mode) || (status.st_mode & 07777U) != 0500U) {
			return 15;
		}
		auto names = std::vector<std::string>{ };
		for (const auto& entry : std::filesystem::directory_iterator{ path }) {
			names.push_back(entry.path().filename().string());
			if (::lstat(entry.path().c_str(), &status) != 0 || !S_ISREG(status.st_mode) || (status.st_mode & 07777U) != 0400U) {
				return 15;
			}
		}
		std::ranges::sort(names);
		const auto hosts = read_text(path / "hosts.yml").value_or("");
		if (names != std::vector<std::string>{ "config.yml", "hosts.yml" } || carries(QString::fromStdString(hosts))
			|| hosts.find("oauth_token") != std::string::npos) {
			return 15;
		}
		return 0;
	}

	/// [[BPR-1370]]. A GraphQL blob read answered from the fixture's store:
	/// `text-<oid>` is a text blob, `binary-<oid>` a binary one, anything else
	/// missing. The viewer is `graphql-viewer` or the fixture account.
	[[nodiscard]] auto stored_graphql_answer(const std::filesystem::path& aRoot, const QJsonObject& aVariables) -> QByteArray
	{
		QJsonObject repository;
		for (int index = 0; aVariables.contains(QStringLiteral("o%1").arg(index)); ++index) {
			const auto oid    = aVariables.value(QStringLiteral("o%1").arg(index)).toString().toStdString();
			const auto alias  = QStringLiteral("b%1").arg(index);
			const auto text   = read_text(aRoot / ("text-" + oid));
			const auto binary = read_text(aRoot / ("binary-" + oid));
			if (text) {
				repository.insert(alias, QJsonObject{ { "oid", QString::fromStdString(oid) }, { "byteSize", static_cast<double>(text->size()) }, { "isBinary", false }, { "isTruncated", false }, { "text", QString::fromStdString(*text) } });
			} else if (binary) {
				repository.insert(alias, QJsonObject{ { "oid", QString::fromStdString(oid) }, { "byteSize", static_cast<double>(binary->size()) }, { "isBinary", true }, { "isTruncated", false }, { "text", QJsonValue::Null } });
			} else {
				repository.insert(alias, QJsonValue::Null);
			}
		}
		auto viewer = read_text(aRoot / "graphql-viewer").value_or(R"({"login":"fixture","databaseId":203})");
		if (std::filesystem::exists(aRoot / "accounts")) {
			const auto account = resolved_account(aRoot);
			viewer             = account ? R"({"login":")" + account->Login + R"(","databaseId":)" + std::to_string(account->Id) + "}" : "{}";
		}
		QJsonObject data{ { "repository", repository }, { "viewer", QJsonDocument::fromJson(QByteArray::fromStdString(viewer)).object() } };
		return QJsonDocument{ QJsonObject{ { "data", data } } }.toJson(QJsonDocument::Compact);
	}

	int fake_gh(const QStringList& aArguments)
	{
		const auto executable = std::filesystem::path{ aArguments[0].toStdString() };
		const auto root       = executable.parent_path();
		count_launch(root);
		const auto accountMode = std::filesystem::exists(root / "accounts");
		if (accountMode) {
			if (const auto violation = account_mode_violation(root, aArguments); violation != 0) {
				return violation;
			}
		}
		if (aArguments.size() >= 3 && aArguments.back() == "--help") {
			if (std::filesystem::exists(root / "wait-gh-help")) {
				std::this_thread::sleep_for(std::chrono::seconds{ 20 });
			}
			if (std::filesystem::exists(root / "overflow-gh-help")) {
				std::cout << std::string(64U * 1024U, 'x');
				return 0;
			}
			if (std::filesystem::exists(root / "stderr-gh-help")) {
				std::cerr << "warning\n";
			}
			const auto    topic = aArguments.mid(1, aArguments.size() - 2).join('-').toStdString();
			std::ifstream help{ root / ("gh-help-" + topic) };
			if (help) {
				std::cout << help.rdbuf();
			} else if (topic == "api") {
				std::cout << "FLAGS\n  -H, --header key:value\n      --hostname string\n  -i, --include\n      --input file\n  -X, --method string\n";
			} else if (topic == "repo-clone") {
				std::cout << "USAGE\n  gh repo clone <repository> [<directory>] [-- <gitflags>...]\n\nFLAGS\n      --no-upstream   Do not add an upstream remote\n";
			} else if (topic == "auth-token") {
				std::cout << "USAGE\n  gh auth token [flags]\nFLAGS\n  -h, --hostname string\n  -u, --user string\n";
			} else if (topic == "auth-git-credential") {
				std::cout << "USAGE\n  gh auth git-credential [flags]\n";
			} else {
				return 1;
			}
			int           exit = 0;
			std::ifstream status{ root / "gh-help-exit" };
			status >> exit;
			return exit;
		}
		if (aArguments.size() == 2 && aArguments[1] == "--version") {
			std::ifstream version{ root / "version" };
			if (version) {
				std::cout << version.rdbuf();
			} else {
				std::cout << "gh version 2.100.0 (fixture)\n";
			}
			return 0;
		}
		if (aArguments.size() == 7 && aArguments[1] == "auth" && aArguments[2] == "token" && aArguments[3] == "--hostname" && aArguments[5] == "--user") {
			const auto secret = accountMode ? read_text(root / ("keychain-" + aArguments[6].toStdString())) : std::optional<std::string>{ "synthetic-fixture-credential" };
			if (!secret) {
				return 1;
			}
			std::cout << *secret << '\n';
			return 0;
		}
		if (aArguments.size() > 2 && (aArguments[1] == "api" || aArguments[1] == "repo")) {
			const auto hostAt = aArguments.indexOf("--hostname");
			const auto host   = hostAt >= 0 ? aArguments[hostAt + 1].toStdString()
				: aArguments[1] == "repo"   ? aArguments[3].mid(8).section('/', 0, 0).toStdString()
											: std::string{ "github.com" };
			const auto name   = gh_cli_credential_environment(host) == cli_credential_environment::github ? "GH_TOKEN" : "GH_ENTERPRISE_TOKEN";
			if (qEnvironmentVariable(name).isEmpty()) {
				return 17;
			}
		}
		if (aArguments.size() > 2 && aArguments[1] == "api" && aArguments[2].contains("/git/blobs/")) {
			if (std::filesystem::exists(root / "wait-blob")) {
				std::this_thread::sleep_for(std::chrono::seconds{ 10 });
			}
			// [[BPR-1370]]. The REST read of a stored blob, text or binary.
			const auto oid    = aArguments[2].section('/', -1).toStdString();
			const auto stored = read_text(root / ("binary-" + oid)).or_else([&] { return read_text(root / ("text-" + oid)); });
			if (stored) {
				const auto content = QByteArray::fromStdString(*stored);
				std::cout << "{\"sha\":\"" << oid << "\",\"size\":" << content.size() << ",\"encoding\":\"base64\",\"content\":\"" << content.toBase64().toStdString() << "\"}";
				return 0;
			}
			std::ifstream response{ root / "blob-response" };
			if (!response) {
				return 1;
			}
			std::cout << response.rdbuf();
			return 0;
		}
		// [[BPR-1327]]. The batched blob read: GraphQL on standard input.
		if (aArguments.size() > 2 && aArguments[1] == "api" && aArguments[2] == "graphql" && aArguments.contains("--input")
			&& !aArguments.contains("--include")) {
			// The child may not write; it checks its own request instead. Each
			// line of graphql-expect must appear in the body, and the query
			// text must carry no object ID.
			const auto request = QTextStream{ stdin }.readAll().toStdString();
			// [[BPR-1359]]. GitHub refuses any other body with HTTP 400 ("Body
			// should be a JSON object"), so the exact bytes are parsed: one
			// object, a string query and an object of variables, nothing else.
			auto       parse    = QJsonParseError{ };
			const auto document = QJsonDocument::fromJson(QByteArray::fromStdString(request), &parse);
			if (parse.error != QJsonParseError::NoError || !document.isObject() || document.object().size() != 2
				|| !document.object().value("query").isString() || !document.object().value("variables").isObject()) {
				return 9;
			}
			std::ifstream expected{ root / "graphql-expect" };
			for (std::string line; std::getline(expected, line);) {
				if (!line.empty() && request.find(line) == std::string::npos) {
					return 7;
				}
			}
			const auto query = request.substr(0U, request.find("\"variables\""));
			if (query.find("oid:\\\"") != std::string::npos || query.find(std::string(40U, 'b')) != std::string::npos) {
				return 8;
			}
			if (std::filesystem::exists(root / "graphql-from-store")) {
				const auto answer = stored_graphql_answer(root, document.object().value("variables").toObject());
				std::cout.write(answer.constData(), answer.size());
				return 0;
			}
			std::ifstream response{ root / "graphql-response" };
			if (!response) {
				return 1;
			}
			std::cout << response.rdbuf();
			return 0;
		}
		if (aArguments.size() > 2 && aArguments[1] == "api") {
			if (std::filesystem::exists(root / "fail-viewer")) {
				return 1;
			}
			if (accountMode) {
				const auto account = resolved_account(root);
				if (!account) {
					return 1;
				}
				std::cout << "HTTP/2.0 200 OK\r\nContent-Type: application/json\r\nX-RateLimit-Limit: 5000\r\nX-RateLimit-Remaining: 4999\r\nX-RateLimit-Used: 1\r\nX-RateLimit-Reset: 2000000000\r\nX-RateLimit-Resource: core\r\n\r\n{\"id\":"
						  << account->Id << ",\"node_id\":\"U_fixture\",\"login\":\"" << account->Login << "\",\"name\":\"Fixture\"}";
				return 0;
			}
			const bool switched = std::filesystem::exists(root / "switch-viewer");
			std::cout << "HTTP/2.0 200 OK\r\nContent-Type: application/json\r\nX-RateLimit-Limit: 5000\r\nX-RateLimit-Remaining: 4999\r\nX-RateLimit-Used: 1\r\nX-RateLimit-Reset: 2000000000\r\nX-RateLimit-Resource: core\r\n\r\n{\"id\":" << (switched ? 999 : 203) << ",\"node_id\":\"U_fixture\",\"login\":\"fixture\",\"name\":\"Fixture\"}";
			return 0;
		}
		if ((aArguments.size() == 19 || aArguments.size() == 20 || aArguments.size() == 21) && aArguments[1] == "repo" && aArguments[2] == "clone") {
			if (std::filesystem::exists(root / "fail-clone")) {
				return 1;
			}
			// [[BPR-1373]]. The clone, and the credential helper it would
			// launch, must act as the account the course expects.
			if (const auto expected = read_text(root / "clone-login"); expected) {
				const auto account = resolved_account(root);
				if (!account || account->Login != *expected) {
					return 12;
				}
			}
			// RFC-BPR-0089. A chain clone asks for more than one generation; the
			// fake records how many and keeps every commit it was asked for.
			const auto chainDepth = aArguments.size() == 21 && aArguments[19].startsWith("--depth=") && aArguments[19] != "--depth=1";
			if (aArguments.size() == 21 && ((!chainDepth && aArguments[19] != "--depth=1") || aArguments[20] != "--filter=blob:none")) {
				return 6;
			}
			// [[BPR-1873]]. A workspace delta borrows the reviewer's clone and
			// asks for no depth; no other twenty-argument clone exists.
			const auto delta = aArguments.size() == 20 && aArguments[19].startsWith("--reference=/");
			// [[BPR-1879]]. The kept clone: every object, no checkout, kept
			// owner-private; its only other twenty-argument shape.
			const auto kept = aArguments.size() == 20 && aArguments[7] == "--no-checkout" && aArguments[9] == "--config" && aArguments[10] == "core.sharedRepository=0600"
				&& std::ranges::none_of(aArguments, [](const QString& aArgument) {
								  return aArgument.startsWith("--depth") || aArgument.startsWith("--filter") || aArgument.startsWith("--revision") || aArgument.startsWith("--reference") || aArgument == "--bare";
							  });
			if (aArguments.size() == 20 && !delta && !kept) {
				return 6;
			}
			if (chainDepth) {
				const auto depth = aArguments[19].mid(8).toInt();
				if (depth < 2 || depth > 251) {
					return 6;
				}
				std::ofstream{ root / "clone-depth" } << depth;
			}
			const std::filesystem::path target{ aArguments[4].toStdString() };
			if (!target.parent_path().filename().string().starts_with("bpr-cli-git-") || target.parent_path().parent_path() != "/private/tmp") {
				return 3;
			}
			if (std::filesystem::exists(root / "wait-clone")) {
				std::this_thread::sleep_for(std::chrono::seconds{ 10 });
			}
			if (std::filesystem::exists(root / "overflow")) {
				std::ofstream out(target.parent_path() / "oversize");
				std::string   block(65536, 'x');
				for (int i = 0; i < 600; ++i) {
					out << block;
				}
				return 4;
			}
			// [[BPR-1879]]. A kept clone has no per-file limit: this writes a
			// file past the 32 MiB a sparse read allows, slowly enough to be
			// seen by the progress sampler, before cloning.
			if (kept && std::filesystem::exists(root / "large-kept")) {
				std::ofstream     out(target.parent_path() / "large", std::ios::binary);
				const std::string block(1024U * 1024U, 'x');
				for (int i = 0; i < 40; ++i) {
					out << block;
					out.flush();
					std::this_thread::sleep_for(std::chrono::milliseconds{ 40 });
				}
				out.close();
				std::this_thread::sleep_for(std::chrono::milliseconds{ 1200 });
			}
			if (delta || kept) {
				// As stock gh does when Git dies at the per-file limit: a pack
				// at the limit is left behind and the clone exits non-zero.
				if (std::filesystem::exists(root / "limit-exit")) {
					std::ofstream     out(target.parent_path() / "oversize", std::ios::binary);
					const std::string block(65536, 'x');
					for (int i = 0; i < 512; ++i) {
						out << block;
					}
					return 1;
				}
				// [[BPR-2497]]. As real Git does when `index-pack` dies at the
				// per-file limit: it removes the clone it was writing, oversize
				// pack and all, and leaves only its words.
				if (std::filesystem::exists(root / "limit-removed")) {
					std::cerr << "fatal: fetch-pack: invalid index-pack output\n";
					return 128;
				}
				// As Git does when the connection is cut part way.
				if (std::filesystem::exists(root / "connection-cut")) {
					std::cerr << "error: RPC failed; curl 92 HTTP/2 stream 5 was not closed cleanly\nfatal: early EOF\nfatal: index-pack failed\n";
					return 128;
				}
				// Real Git clones the fixture source with the same flags, so the
				// negotiation and the objects received are Git's own, and its
				// words reach the caller as stock gh passes them on.
				auto arguments = QStringList{ "clone" };
				arguments << aArguments.mid(7);
				arguments << QStringLiteral("file://%1").arg(QString::fromStdString((root / "source.git").string())) << aArguments[4];
				auto environment = QProcessEnvironment::systemEnvironment();
				environment.insert("GIT_ALLOW_PROTOCOL", "file");
				QProcess process;
				process.setProcessChannelMode(QProcess::ForwardedErrorChannel);
				process.setProcessEnvironment(environment);
				process.start("/usr/bin/git", arguments);
				// No deadline of the fake's own: the runner under test
				// supervises this process group and owns every clone bound
				// (a minute without progress, thirty in all). A fixture bound
				// of 30 s killed a slow clone on a loaded host, and Git's
				// "early EOF" then read as a network failure.
				if (!process.waitForFinished(-1) || process.exitStatus() != QProcess::NormalExit) {
					return 7;
				}
				return process.exitCode() == 0 ? 0 : 8;
			}
			std::error_code error;
			std::filesystem::copy(root / "source.git", target, std::filesystem::copy_options::recursive, error);
			if (error) {
				return 5;
			}
			if (aArguments.size() == 21) {
				std::ifstream omitted{ root / (chainDepth ? "chain-omitted" : "sparse-omitted") };
				std::string   oid;
				while (omitted >> oid) {
					std::filesystem::remove(target / "objects" / oid.substr(0, 2) / oid.substr(2));
				}
			}
			if (aArguments.size() == 21 && std::filesystem::exists(root / "missing-sparse")) {
				std::filesystem::remove_all(target / "objects");
			}
			if (aArguments.size() == 21 && std::filesystem::exists(root / "missing-sparse-tree")) {
				std::ifstream input{ root / "missing-sparse-tree" };
				std::string   tree;
				input >> tree;
				std::filesystem::remove(target / "objects" / tree.substr(0, 2) / tree.substr(2));
			}
			std::cerr << "bounded fixture progress\n";
			return 0;
		}
		return 2;
	}
	int fake_git(const QStringList& aArguments)
	{
		const auto root = std::filesystem::path{ aArguments[0].toStdString() }.parent_path();
		if (aArguments.size() == 2 && aArguments[1] == "--version") {
			if (std::filesystem::exists(root / "fail-git-version")) {
				return 1;
			}
			std::ifstream version{ root / "git-version" };
			std::cout << version.rdbuf();
			return 0;
		}
		if (aArguments.size() == 3 && aArguments[1] == "clone" && aArguments[2] == "-h") {
			if (std::filesystem::exists(root / "wait-git-help")) {
				std::this_thread::sleep_for(std::chrono::seconds{ 20 });
			}
			if (std::filesystem::exists(root / "overflow-git-help")) {
				std::cout << std::string(32U * 1024U, 'x');
				return 129;
			}
			std::ifstream help{ root / "git-help" };
			if (help) {
				std::cout << help.rdbuf();
				int           exit = 129;
				std::ifstream status{ root / "git-help-exit" };
				status >> exit;
				return exit;
			}
		}
		QProcess process;
		process.setProcessEnvironment(QProcessEnvironment::systemEnvironment());
		process.start("/usr/bin/git", aArguments.mid(1));
		// As for the fake's clone: the runner under test owns the deadline of
		// every Git request it launches, so the stand-in sets none.
		if (!process.waitForStarted(-1)) {
			return 2;
		}
		const std::string input{ std::istreambuf_iterator<char>{ std::cin }, std::istreambuf_iterator<char>{ } };
		process.write(QByteArray::fromStdString(input));
		process.closeWriteChannel();
		if (!process.waitForFinished(-1)) {
			return 3;
		}
		const auto output = process.readAllStandardOutput();
		std::cout.write(output.constData(), output.size());
		return process.exitStatus() == QProcess::NormalExit ? process.exitCode() : 4;
	}
	class discard final : public application::git_smart_wire_consumer
	{
	public:
		bool consume(std::span<const std::byte>) noexcept override
		{
			++Calls;
			return true;
		}
		unsigned Calls = 0;
	};
	/// [[BPR-1370]]. Counts the gh processes the fixture launches.
	class launch_counter
	{
	public:
		explicit launch_counter(std::filesystem::path aRoot)
			: Root{ std::move(aRoot) }
		{
			std::random_device random;
			for (int attempt = 0; attempt < 8 && Semaphore == SEM_FAILED; ++attempt) {
				Name      = "/bpr1370-" + std::to_string(random() % 100000000U);
				Semaphore = sem_open(Name.c_str(), O_CREAT | O_EXCL, 0600, 0U);
			}
			expect(Semaphore != SEM_FAILED, "a fresh launch-counting semaphore");
			write(Root / "process-semaphore", Name);
		}
		launch_counter(const launch_counter&)                    = delete;
		auto operator=(const launch_counter&) -> launch_counter& = delete;
		~launch_counter()
		{
			std::error_code error;
			std::filesystem::remove(Root / "process-semaphore", error);
			sem_close(Semaphore);
			sem_unlink(Name.c_str());
		}
		/// Launches since the last call.
		[[nodiscard]] auto take() -> unsigned
		{
			unsigned count = 0U;
			while (sem_trywait(Semaphore) == 0) {
				++count;
			}
			return count;
		}

	private:
		std::filesystem::path Root;
		std::string           Name;
		sem_t*                Semaphore = SEM_FAILED;
	};

	class queued_effects final : public application::effect_executor
	{
	public:
		void post(std::function<void()> aTask) override { Tasks.push_back(std::move(aTask)); }
		void drain()
		{
			while (!Tasks.empty()) {
				auto task = std::move(Tasks.front());
				Tasks.pop_front();
				task();
			}
		}

	private:
		std::deque<std::function<void()>> Tasks;
	};

	/// [[BPR-1373]]. Every launch the lease's own runner made: its arguments,
	/// environment values, standard input and kept output, as one text each.
	[[nodiscard]] auto recorded_launches() -> std::vector<std::string>&
	{
		static std::vector<std::string> launches;
		return launches;
	}

	class recording_process final : public github_cli_process_port
	{
	public:
		explicit recording_process(std::unique_ptr<github_cli_process_port> aInner)
			: Inner{ std::move(aInner) }
		{ }
		auto run(const github_cli_process_request& aRequest, std::stop_token aStop) -> github_cli_process_result override
		{
			auto text = aRequest.Executable + '\n' + aRequest.StandardInput + '\n';
			for (const auto& argument : aRequest.Arguments) {
				text += argument + '\n';
			}
			for (const auto& entry : aRequest.Environment) {
				text += entry.Name + '=' + entry.Value + '\n';
			}
			auto result = Inner->run(aRequest, aStop);
			if (result) {
				text += result->StandardOutput;
			}
			recorded_launches().push_back(std::move(text));
			return result;
		}

		auto acquire_sensitive(const github_cli_process_request& aRequest, std::stop_token aStop, std::shared_ptr<const void> aLifetime) -> cli_sensitive_result override
		{
			return Inner->acquire_sensitive(aRequest, aStop, std::move(aLifetime));
		}
		auto run_credentialed(const github_cli_process_request& aRequest, cli_transient_credential aCredential, cli_credential_environment aEnvironment, std::stop_token aStop) -> github_cli_process_result override
		{
			const auto  result = Inner->run_credentialed(aRequest, std::move(aCredential), aEnvironment, aStop);
			std::string facts;
			for (const auto& argument : aRequest.Arguments) {
				facts += argument + '\n';
			}
			for (const auto& entry : aRequest.Environment) {
				facts += entry.Name + '=' + entry.Value + '\n';
			}
			if (result) {
				facts += result->StandardOutput;
			}
			recorded_launches().push_back(std::move(facts));
			return result;
		}

	private:
		std::unique_ptr<github_cli_process_port> Inner;
	};

	/// The composition's CLI read transport (`owned_cli_read_transport`):
	/// one gh_cli_transport over one process runner for the account's own
	/// requests, and an exact Git transport per comparison read.
	class fixture_cli_transport final : public github_wire_transport_port,
										public application::git_smart_transport_factory_port,
										public std::enable_shared_from_this<fixture_cli_transport>
	{
	public:
		fixture_cli_transport(const validated_github_host_profile& aProfile, const validated_gh_cli_configuration& aConfiguration,
							  core::github_session_request_context aSession)
			: Process{ std::make_unique<recording_process>(make_github_cli_process_runner()) }
			, Transport{ aProfile, aConfiguration, *Process }
			, Profile{ aProfile }
			, Configuration{ aConfiguration }
			, Session{ aSession }
		{ }
		auto perform(const github_wire_request& aRequest, std::stop_token aStop) -> github_wire_completion override
		{
			return Transport.perform(aRequest, aStop);
		}
		auto strict_cli() const noexcept -> bool override { return true; }
		auto begin_operation(std::stop_token aStop) -> github_wire_operation override { return Transport.begin_operation(aStop); }
		auto supports_sparse_commit_trees() const noexcept -> bool override { return true; }
		auto acquire(const application::git_smart_request_context& aContext)
			-> application::git_smart_transport_result<application::git_smart_transport> override
		{
			return make_gh_cli_git_smart_transport(Profile, Configuration, "/usr/bin/git", Session, aContext,
												   [self = shared_from_this()] { return self->Transport.configuration_unchanged(); });
		}

	private:
		std::unique_ptr<github_cli_process_port> Process;
		gh_cli_transport                         Transport;
		validated_github_host_profile            Profile;
		validated_gh_cli_configuration           Configuration;
		core::github_session_request_context     Session;
	};

	class fixture_cli_factory final : public github_wire_transport_factory_port
	{
	public:
		explicit fixture_cli_factory(const validated_gh_cli_configuration& aConfiguration)
			: Configuration{ aConfiguration }
		{ }
		auto make_bootstrap(const validated_github_host_profile&, core::github_session_request_context, application::github_credential_material) noexcept
			-> github_wire_transport_factory_result override
		{
			return unavailable();
		}
		auto make_account(const validated_github_host_profile&, application::github_credential_retrieve_success) noexcept
			-> github_wire_transport_factory_result override
		{
			return unavailable();
		}
		auto supports_cli() const noexcept -> bool override { return true; }
		auto make_cli(const validated_github_host_profile& aProfile, core::github_session_request_context aContext) noexcept
			-> github_wire_transport_factory_result override
		{
			try {
				return std::make_shared<fixture_cli_transport>(aProfile, Configuration, aContext);
			} catch (...) {
				return unavailable();
			}
		}

	private:
		[[nodiscard]] static auto unavailable() noexcept -> github_wire_transport_factory_result
		{
			return std::unexpected{ application::github_provider_error{
				.Failure           = application::github_provider_failure::unavailable,
				.RetryAfterSeconds = std::nullopt,
				.RateLimits        = { },
				.RateLimitCause    = std::nullopt,
			} };
		}
		validated_gh_cli_configuration Configuration;
	};

	/// The provider's CLI sign-in, from `gh api user`: the account lease the
	/// application reads a comparison's blobs through.
	struct cli_account_lease
	{
		cli_account_lease(const validated_github_host_profile& aProfile, const validated_gh_cli_configuration& aConfiguration,
						  const core::github_session_request_context& aSession, const std::string_view aLogin = "fixture")
			: Factory{ std::make_shared<fixture_cli_factory>(aConfiguration) }
		{
			auto provider = make_github_provider(std::span<const validated_github_host_profile>{ &aProfile, 1U }, Effects, Factory);
			expect(provider.has_value(), "the provider composes over the fixture CLI");
			Provider               = std::move(*provider);
			const auto  completion = sign_in(aProfile, aSession);
			const auto* success    = completion ? std::get_if<application::github_viewer_success>(&*completion) : nullptr;
			expect(success != nullptr && success->Viewer.Account == core::github_account_id{ 203U } && success->Viewer.Login == aLogin,
				   "the CLI sign-in observes the fixture account");
			Lease = success->AccountTransport;
			Git   = dynamic_cast<application::git_smart_transport_factory_port*>(Lease.get());
			expect(Git != nullptr, "the CLI account lease reads Git objects");
		}

		/// One CLI sign-in through this lease's provider.
		[[nodiscard]] auto sign_in(const validated_github_host_profile& aProfile, const core::github_session_request_context& aSession)
			-> std::optional<application::github_viewer_completion>
		{
			const application::github_viewer_request request{
				.Context   = aSession,
				.Authority = {
					.Profile               = aProfile.profile(),
					.ProfileRevision       = aProfile.revision(),
					.Host                  = aProfile.host(),
					.Hostname              = application::github_canonical_hostname{ aProfile.hostname() },
					.ServerContract        = aProfile.server_contract(),
					.Authentication        = aProfile.authentication_transport(),
					.ProbeContractRevision = application::github_probe_contract_revision{ 1U },
				},
				.Attempt = application::github_provider_attempt{ 1U },
			};
			std::optional<application::github_viewer_completion> completion;
			Provider->observe_viewer({ .Request = request, .Authentication = std::monostate{ } }, [&](auto aCompletion) { completion = std::move(aCompletion); });
			Effects.drain();
			return completion;
		}

		queued_effects                                 Effects;
		std::shared_ptr<fixture_cli_factory>           Factory;
		std::unique_ptr<github_provider>               Provider;
		application::github_account_transport          Lease;
		application::git_smart_transport_factory_port* Git = nullptr;
	};

	/// [[BPR-1370]]. A cold open of one modified file through the shipped
	/// account lease: both sides' exact reads, over real gh processes, counted.
	void cold_open_course(const std::filesystem::path& aRoot, const validated_github_host_profile& aProfile,
						  const validated_gh_cli_configuration& aConfiguration, const core::github_session_request_context& aSession,
						  const application::git_smart_request_context& aContext, const QByteArray& aLeft, const QByteArray& aRight)
	{
		const auto left      = *core::parse_git_blob_oid(aLeft.toStdString());
		const auto right     = *core::parse_git_blob_oid(aRight.toStdString());
		const auto leftText  = std::string{ "complete local contents\n" };
		const auto rightText = std::string{ "changed local contents\n" };
		const auto read      = [&](application::git_smart_transport& aTransport, const core::git_blob_oid& aBlob) {
			return aTransport->read_exact_blob({ aContext, aBlob, application::maximum_git_exact_blob_bytes }, { });
		};
		const auto asText = [](const std::vector<std::byte>& aBytes) {
			return std::string{ reinterpret_cast<const char*>(aBytes.data()), aBytes.size() };
		};
		write(aRoot / "graphql-from-store", "1");
		write(aRoot / ("text-" + aLeft.toStdString()), leftText);
		write(aRoot / ("text-" + aRight.toStdString()), rightText);
		launch_counter launches{ aRoot };
		{
			cli_account_lease lease{ aProfile, aConfiguration, aSession };
			const auto        signIn = launches.take();
			expect(signIn == 7U, "a new connection launches its five qualification probes, named credential lookup and viewer read");
			auto transport = lease.Git->acquire(aContext);
			expect(transport.has_value(), "the lease acquires an exact Git transport");
			expect((*transport)->supports_exact_blob_batches(), "the signed-in CLI transport offers exact blob batching to the file opener");
			const auto leftBytes  = read(*transport, left);
			const auto rightBytes = read(*transport, right);
			const auto open       = launches.take();
			expect(leftBytes && asText(*leftBytes) == leftText && rightBytes && asText(*rightBytes) == rightText,
				   "both sides of a cold open read their verified text through the account lease");
			expect(open == 4U, "each side uses one named credential and one self-identifying GraphQL read");
			const application::git_smart_exact_blobs_request pair{ aContext, { left, right }, application::maximum_git_exact_blob_batch_bytes };
			const auto                                       both         = (*transport)->read_exact_blobs(pair, { });
			const auto                                       pairLaunches = launches.take();
			std::cout << "cold open of a text file: sign-in " << signIn << " gh processes, separate reads " << open << ", paired read " << pairLaunches << '\n';
			expect(both && both->size() == 2U && both->front() == *leftBytes && both->back() == *rightBytes && pairLaunches == 2U,
				   "the same two verified texts take one credential acquisition and one API process together");
			write(aRoot / "fail-viewer", "1");
			const auto unobserved = read(*transport, left);
			std::filesystem::remove(aRoot / "fail-viewer");
			expect(unobserved && asText(*unobserved) == leftText && launches.take() == 2U,
				   "a text read makes no separate account observation: it reads while every gh api user call fails");

			// A binary side keeps the REST read and both pairs of observations.
			std::filesystem::remove(aRoot / ("text-" + aRight.toStdString()));
			write(aRoot / ("binary-" + aRight.toStdString()), rightText);
			const auto binary         = read(*transport, right);
			const auto binaryLaunches = launches.take();
			std::cout << "binary side: " << binaryLaunches << " gh processes\n";
			expect(binary && asText(*binary) == rightText && binaryLaunches == 5U,
				   "a binary blob falls back to the REST read: one GraphQL attempt, then the read between its "
				   "account observations, sharing the one acquisition across GraphQL and REST");
			const auto mixed = (*transport)->read_exact_blobs(pair, { });
			expect(mixed && mixed->size() == 2U && mixed->front() == *leftBytes && !mixed->back() && launches.take() == 2U,
				   "a mixed batch returns the complete text side");
			const application::git_smart_exact_blob_request fallback{ aContext, right, application::maximum_git_exact_blob_bytes, true };
			const auto                                      exact = (*transport)->read_exact_blob(fallback, { });
			expect(exact == binary && launches.take() == 4U, "the omitted side takes checked REST without repeating its text query");
			write(aRoot / "fail-viewer", "1");
			const auto binaryUnobserved = (*transport)->read_exact_blob(fallback, { });
			std::filesystem::remove(aRoot / "fail-viewer");
			expect(!binaryUnobserved && launches.take() == 2U, "the post-batch REST fallback still refuses an unobserved account");
			std::filesystem::remove(aRoot / ("binary-" + aRight.toStdString()));
			write(aRoot / ("text-" + aRight.toStdString()), rightText);
		}
		for (const std::string_view viewer : { R"({"login":"other","databaseId":203})", R"({"login":"fixture","databaseId":999})" }) {
			cli_account_lease lease{ aProfile, aConfiguration, aSession };
			auto              transport = lease.Git->acquire(aContext);
			expect(transport.has_value(), "a fresh lease acquires an exact Git transport");
			static_cast<void>(launches.take());
			write(aRoot / "graphql-viewer", viewer);
			const auto refused = read(*transport, left);
			std::filesystem::remove(aRoot / "graphql-viewer");
			expect(!refused && refused.error().Failure == application::git_smart_transport_failure::authentication && (*transport)->revoked(),
				   "a text read whose answer names another account or login is refused and revokes the read");
			expect(launches.take() == 2U, "the refused read acquired once and made one API process and did not fall back to REST");
			const auto again = read(*transport, left);
			expect(!again && launches.take() == 0U, "the refused lease reads nothing more, even with the account back");
			expect(!lease.Git->supports_sparse_commit_trees() && !lease.Git->acquire(aContext).has_value(),
				   "a mismatch refuses the whole account lease, as an observed mismatch does");
		}
		std::filesystem::remove(aRoot / "graphql-from-store");
		std::filesystem::remove(aRoot / ("text-" + aLeft.toStdString()));
		std::filesystem::remove(aRoot / ("text-" + aRight.toStdString()));
	}

	/// [[BPR-1373]]. A pinned CLI profile over a fixture gh holding three
	/// accounts: each read stays on the pinned account while gh's active
	/// account switches, the clone inherits the chosen credential, and a missing
	/// named credential refuses before API or helper launch.
	void pinned_account_course(const std::filesystem::path& aRoot, const validated_github_host_profile& aUnpinnedProfile,
							   const validated_gh_cli_configuration& aConfiguration, const core::github_session_request_context& aSession,
							   const application::git_smart_request_context& aContext, const QByteArray& aBlob)
	{
		const auto canaries = std::array<std::string, 3U>{ "gho_bpr1373CanaryOwner000000000000000000", "gho_bpr1373CanaryTester00000000000000000",
														   "gho_bpr1373CanaryOther000000000000000000" };
		write(aRoot / "accounts", "owner 301\ntester 203\nother 302\n");
		write(aRoot / "keychain-owner", canaries[0]);
		write(aRoot / "keychain-tester", canaries[1]);
		write(aRoot / "keychain-other", canaries[2]);
		write(aRoot / "issued-owner", canaries[0]);
		write(aRoot / "issued-tester", canaries[1]);
		write(aRoot / "issued-other", canaries[2]);
		write(aRoot / "active-account", "owner");
		write(aRoot / "graphql-from-store", "1");
		write(aRoot / ("text-" + aBlob.toStdString()), "complete local contents\n");
		recorded_launches().clear();
		launch_counter launches{ aRoot };

		auto candidate            = cloud_candidate();
		candidate.CliAccountLogin = "tester";
		const auto profile        = validate_github_host_profile(candidate);
		const auto pinned         = pin_gh_cli_configuration(aConfiguration, "github.com", "tester");
		expect(profile && profile->cli_account_login() == "tester" && pinned, "a CLI profile and its configuration pin the tester account");
		const auto blob = *core::parse_git_blob_oid(aBlob.toStdString());
		const auto read = [&](application::git_smart_transport& aTransport) {
			return aTransport->read_exact_blob({ aContext, blob, application::maximum_git_exact_blob_bytes }, { });
		};
		const auto leftovers = [&] {
			auto count = 0U;
			for (const auto& entry : std::filesystem::directory_iterator{ aConfiguration.neutral_working_directory() }) {
				count += entry.path().filename().string().starts_with(gh_cli_account_directory_prefix) ? 1U : 0U;
			}
			return count;
		};
		constexpr application::git_protocol_v2_fetch_limits limits{ .MaximumWireBytes = 1048576, .MaximumPackBytes = 1048576, .MaximumProgressBytes = 1024, .MaximumPackets = 1024 };

		write(aRoot / "require-pin", "1");
		write(aRoot / "clone-login", "tester");
		{
			cli_account_lease lease{ *profile, *pinned, aSession, "tester" };
			auto              transport = lease.Git->acquire(aContext);
			expect(transport && read(*transport), "a pinned lease signs in and reads as tester while owner is gh's active account");
			for (const auto* active : { "other", "tester", "owner" }) {
				write(aRoot / "active-account", active);
				expect(read(*transport).has_value() && !(*transport)->revoked(),
					   "a pinned read stays on its account while gh's active account switches");
			}
			recording_pack_sink sink{ core::git_hash_algorithm::sha1 };
			const auto          fetched = application::acquire_git_protocol_v2_pack(**transport, aContext, { }, sink, limits, { });
			expect(fetched.has_value() && sink.Finished, "the clone runs pinned: the fixture refuses a clone acting as any other account");
			write(aRoot / "clone-login", "owner");
			recording_pack_sink refusedSink{ core::git_hash_algorithm::sha1 };
			const auto          refusedClone = application::acquire_git_protocol_v2_pack(**transport, aContext, { }, refusedSink, limits, { });
			const auto*         refusedError = refusedClone ? nullptr : std::get_if<application::git_smart_transport_error>(&refusedClone.error());
			expect(refusedError && refusedError->Step == application::git_smart_transport_step::clone && refusedSink.Received.empty(),
				   "the fixture's clone check is live: a clone it does not see as the expected account fails");
			write(aRoot / "clone-login", "tester");
		}
		expect(leftovers() == 0U, "every pinned launch removed its private configuration");

		// Before [[BPR-1373]] every profile was unpinned and followed gh's active
		// account; the switch refuses that lease.
		std::filesystem::remove(aRoot / "require-pin");
		std::filesystem::remove(aRoot / "clone-login");
		write(aRoot / "active-account", "tester");
		{
			auto             process = make_github_cli_process_runner();
			gh_cli_transport legacy{ aUnpinnedProfile, aConfiguration, *process };
			expect(!legacy.begin_operation({ }), "an old unpinned connection cannot acquire any authenticated operation");
		}

		// Named acquisition fails after sign-out before API or helper launch,
		// even though another stored credential remains usable.
		write(aRoot / "require-pin", "1");
		{
			cli_account_lease lease{ *profile, *pinned, aSession, "tester" };
			auto              transport = lease.Git->acquire(aContext);
			expect(transport && read(*transport), "a pinned lease reads before its account signs out");
			static_cast<void>(launches.take());
			std::filesystem::remove(aRoot / "keychain-tester");
			const auto fallback = read(*transport);
			expect(!fallback && fallback.error().Failure == application::git_smart_transport_failure::authentication,
				   "missing named acquisition refuses the read without trying the usable active credential");
			expect(launches.take() == 1U, "missing selected credential launches only the named lookup");
			const auto  signIn = lease.sign_in(*profile, aSession);
			const auto* error  = signIn ? std::get_if<application::github_viewer_error>(&*signIn) : nullptr;
			expect(error && error->Error.Failure == application::github_provider_failure::authentication && error->Error.CliCredentialUnavailable,
				   "signing in again reports selected credential unavailable without using the active account");
			expect(launches.take() == 1U, "failed connection validation makes no API request after named acquisition fails");
			write(aRoot / "keychain-tester", canaries[0]);
			const auto  mislabelled = lease.sign_in(*profile, aSession);
			const auto* wrongSecret = mislabelled ? std::get_if<application::github_viewer_error>(&*mislabelled) : nullptr;
			expect(wrongSecret && wrongSecret->Error.AccountMismatch, "a credential stored under the chosen login but belonging to another identity is refused");
			write(aRoot / "keychain-tester", canaries[1]);
			const auto again = lease.sign_in(*profile, aSession);
			expect(again && std::holds_alternative<application::github_viewer_success>(*again), "signed back in, the pinned profile signs in again");
			write(aRoot / "accounts", "owner 301\ntester 204\nother 302\n");
			const auto  renamed      = lease.sign_in(*profile, aSession);
			const auto* renamedError = renamed ? std::get_if<application::github_viewer_error>(&*renamed) : nullptr;
			expect(renamedError && renamedError->Error.AccountMismatch,
				   "a login that now names another account ID is refused: the profile is bound to host, login and account ID");
			write(aRoot / "accounts", "owner 301\ntester 203\nother 302\n");
		}
		expect(leftovers() == 0U, "refused and fallen-back launches removed their private configurations too");

		auto recorded = 0U;
		for (const auto& text : recorded_launches()) {
			++recorded;
			for (const auto& canary : canaries) {
				expect(text.find(canary) == std::string::npos, "no keychain token appears in a launch's arguments, environment, input or output");
			}
			expect(text.find("GH_TOKEN") == std::string::npos && text.find("GITHUB_TOKEN") == std::string::npos,
				   "generic launch records contain no token-variable entry");
		}
		expect(recorded > 0U, "the lease's launches were recorded");
		std::cout << "pinned account course: " << recorded << " lease launches recorded, none carrying a token\n";
		for (const auto* name : { "accounts", "keychain-owner", "keychain-tester", "keychain-other", "issued-owner", "issued-tester", "issued-other", "active-account", "graphql-from-store", "require-pin" }) {
			std::filesystem::remove(aRoot / name);
		}
		std::filesystem::remove(aRoot / ("text-" + aBlob.toStdString()));
	}

	/// [[BPR-1496]]. The two probe deadlines the contract must wait out, ten
	/// seconds each: Git's `clone -h` and gh's first help topic. A held probe
	/// is killed at the deadline, so its wait is idle time, and it used to add
	/// twenty seconds to a serial course already spending about thirty-five on
	/// gh launches. Each held probe blocks every launch of its kind in its
	/// root, so they run on a fixture root of their own, beside the main course,
	/// with the same transports, files and checks: cancelled while running,
	/// then timed out, then (gh) repaired through the same exact authority.
	void probe_deadline_course(const std::filesystem::path& aExecutable, const std::filesystem::path& aSource,
							   const validated_github_host_profile& aProfile, const validated_github_host_profile& aEnterpriseProfile,
							   const core::github_session_request_context& aSession, const application::git_smart_request_context& aContext,
							   const std::string& aSparseOmitted)
	{
		QTemporaryDir temporary{ QStringLiteral("/private/tmp/bpr-bridge-test-XXXXXX") };
		expect(temporary.isValid(), "deadline course root");
		const std::filesystem::path root{ temporary.path().toStdString() };
		for (const auto* name : { "gh", "git" }) {
			std::filesystem::copy_file(aExecutable, root / name);
			std::filesystem::permissions(root / name, std::filesystem::perms::owner_all);
		}
		std::filesystem::create_directory(root / "neutral");
		std::filesystem::create_directory(root / "home");
		std::filesystem::copy(aSource, root / "source.git", std::filesystem::copy_options::recursive);
		write(root / "git-version", "git version 2.54.0 (Apple Git-157)\n");
		write(root / "sparse-omitted", aSparseOmitted);
		const auto unpinned                = validate_gh_cli_configuration({ .Executable = root / "gh", .NeutralWorkingDirectory = root / "neutral", .Platform = gh_cli_macos_environment_facts{ .HomeDirectory = root / "home" }, .Https = { } });
		const auto configuration           = unpinned ? pin_gh_cli_configuration(*unpinned, "github.com", "fixture") : std::nullopt;
		const auto enterpriseConfiguration = unpinned ? pin_gh_cli_configuration(*unpinned, aEnterpriseProfile.hostname(), "fixture") : std::nullopt;
		expect(configuration.has_value() && enterpriseConfiguration.has_value(), "deadline course configurations");
		constexpr application::git_protocol_v2_fetch_limits limits{ .MaximumWireBytes = 1048576, .MaximumPackBytes = 1048576, .MaximumProgressBytes = 1024, .MaximumPackets = 1024 };

		auto probeTransport = make_gh_cli_git_smart_transport(aEnterpriseProfile, *enterpriseConfiguration, root / "git", aSession, aContext, [] { return true; });
		expect(probeTransport.has_value(), "deadline course Git transport");
		write(root / "wait-git-help", "1");
		{
			std::stop_source    stop;
			std::jthread        cancel{ [&] { std::this_thread::sleep_for(std::chrono::milliseconds{400}); stop.request_stop(); } };
			recording_pack_sink cancelledSink{ core::git_hash_algorithm::sha1 };
			const auto          started = std::chrono::steady_clock::now();
			const auto          result  = application::acquire_git_protocol_v2_pack(**probeTransport, aContext, { }, cancelledSink, limits, stop.get_token());
			const auto*         error   = result ? nullptr : std::get_if<application::git_smart_transport_error>(&result.error());
			expect(error && error->Failure == application::git_smart_transport_failure::cancelled && cancelledSink.Received.empty() && std::chrono::steady_clock::now() - started < std::chrono::seconds{ 3 }, "running capability cancellation is bounded, reaped and publishes nothing");
		}
		recording_pack_sink timedOutSink{ core::git_hash_algorithm::sha1 };
		const auto          timedOutHelp  = application::acquire_git_protocol_v2_pack(**probeTransport, aContext, { }, timedOutSink, limits, { });
		const auto*         timedOutError = timedOutHelp ? nullptr : std::get_if<application::git_smart_transport_error>(&timedOutHelp.error());
		expect(timedOutError && timedOutError->Failure == application::git_smart_transport_failure::timeout && timedOutError->Step == application::git_smart_transport_step::git_capability_probe && timedOutSink.Received.empty(), "capability probe deadline preserves a typed timeout without publishing content");
		std::filesystem::remove(root / "wait-git-help");

		write(root / "version", "gh version 2.120.0 (fixture)\n");
		auto sparseContext            = aContext;
		sparseContext.AcquisitionMode = application::git_smart_acquisition_mode::sparse_commit_trees;
		auto sparseTransport          = make_gh_cli_git_smart_transport(aProfile, *configuration, "/usr/bin/git", aSession, sparseContext, [] { return true; });
		expect(sparseTransport.has_value(), "deadline course sparse transport");
		recording_pack_sink admittedSink{ core::git_hash_algorithm::sha1 };
		expect(application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, admittedSink, limits, { }).has_value() && admittedSink.Finished,
			   "the deadline course's gh is admitted before its help probe is held");
		write(root / "wait-gh-help", "1");
		change_fixture_gh(root);
		{
			std::stop_source    stop;
			std::jthread        cancel{ [&] { std::this_thread::sleep_for(std::chrono::milliseconds{ 400 }); stop.request_stop(); } };
			recording_pack_sink cancelledSink{ core::git_hash_algorithm::sha1 };
			const auto          started   = std::chrono::steady_clock::now();
			const auto          cancelled = application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, cancelledSink, limits, stop.get_token());
			const auto*         error     = cancelled ? nullptr : std::get_if<application::git_smart_transport_error>(&cancelled.error());
			expect(error && error->Failure == application::git_smart_transport_failure::cancelled && cancelledSink.Received.empty()
					   && std::chrono::steady_clock::now() - started < std::chrono::seconds{ 3 },
				   "cancelling a running gh probe is bounded, reaped and publishes nothing");
		}
		{
			// The sandboxed fake cannot record calls, so a viewer read or clone
			// reached before refusal would fail and change the reported step.
			write(root / "fail-viewer", "1");
			write(root / "fail-clone", "1");
			recording_pack_sink refused{ core::git_hash_algorithm::sha1 };
			const auto          refusal = application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, refused, limits, { });
			const auto*         error   = refusal ? nullptr : std::get_if<application::git_smart_transport_error>(&refusal.error());
			std::filesystem::remove(root / "fail-viewer");
			std::filesystem::remove(root / "fail-clone");
			expect(error && error->Step == application::git_smart_transport_step::cli_capability_probe && error->Failure == application::git_smart_transport_failure::timeout
					   && refused.Received.empty() && !refused.Finished,
				   "refused gh keeps its typed boundary before any viewer read or remote acquisition: help timeout");
		}
		std::filesystem::remove(root / "wait-gh-help");
		recording_pack_sink repairedSink{ core::git_hash_algorithm::sha1 };
		expect(application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, repairedSink, limits, { }).has_value() && repairedSink.Finished,
			   "a repaired gh retries through the same exact authority");
	}

	void contract()
	{
		QTemporaryDir temporary{ QStringLiteral("/private/tmp/bpr-bridge-test-XXXXXX") };
		expect(temporary.isValid(), "test root");
		const std::filesystem::path root{ temporary.path().toStdString() };
		const auto                  executable = root / "gh";
		std::filesystem::copy_file(QCoreApplication::applicationFilePath().toStdString(), executable);
		std::filesystem::permissions(executable, std::filesystem::perms::owner_all);
		std::filesystem::create_directory(root / "neutral");
		std::filesystem::create_directory(root / "home");
		const auto source = root / "source.git";
		git(root, { "init", "--bare", QString::fromStdString(source.string()) });
		const auto scope                = "--git-dir=" + QString::fromStdString(source.string());
		const auto blob                 = git(root, { scope, "hash-object", "-w", "--stdin" }, "complete local contents\n");
		const auto changedBlob          = git(root, { scope, "hash-object", "-w", "--stdin" }, "changed local contents\n");
		const auto secondaryBlob        = git(root, { scope, "hash-object", "-w", "--stdin" }, "secondary base contents\n");
		const auto changedSecondaryBlob = git(root, { scope, "hash-object", "-w", "--stdin" }, "secondary head contents\n");
		const auto baseTree             = git(root, { scope, "mktree" }, "100644 blob " + blob + "\tfile.txt\n100644 blob " + secondaryBlob + "\tsecondary.txt\n");
		const auto tree                 = git(root, { scope, "mktree" }, "100644 blob " + changedBlob + "\tfile.txt\n100644 blob " + changedSecondaryBlob + "\tsecondary.txt\n");
		const auto ancestor             = git(root, { scope, "commit-tree", baseTree }, "ancestor\n");
		const auto base                 = git(root, { scope, "commit-tree", baseTree, "-p", ancestor }, "base\n");
		const auto head                 = git(root, { scope, "commit-tree", tree, "-p", base }, "head\n");
		auto       context              = smart_context();
		context.Revision.Base           = *core::parse_git_commit_oid(base.toStdString());
		context.Revision.Head           = *core::parse_git_commit_oid(head.toStdString());
		const auto profile              = validate_github_host_profile(cloud_candidate());
		expect(profile.has_value(), "profile");
		const auto syntheticGit = root / "git";
		std::filesystem::copy_file(QCoreApplication::applicationFilePath().toStdString(), syntheticGit);
		std::filesystem::permissions(syntheticGit, std::filesystem::perms::owner_all);
		write(root / "git-version", "git version 2.54.0 (Apple Git-157)\n");
		const auto unpinnedConfiguration = validate_gh_cli_configuration({ .Executable = executable, .NeutralWorkingDirectory = root / "neutral", .Platform = gh_cli_macos_environment_facts{ .HomeDirectory = root / "home" }, .Https = { } });
		const auto configuration         = pin_gh_cli_configuration(*unpinnedConfiguration, "github.com", "fixture");
		expect(configuration.has_value(), "configuration");
		const core::github_session_request_context session{ .Request = core::request_id{ 101 }, .ApplicationSession = context.ApplicationSession, .Profile = profile->profile(), .IdentityGeneration = core::github_identity_generation{ 207 } };
		auto                                       fixtureProcess = make_github_cli_process_runner();
		const auto                                 versionCheck   = fixtureProcess->run(compile_gh_cli_version_request(*configuration), { });
		if (!versionCheck) {
			std::cerr << "version failure " << static_cast<int>(versionCheck.error()) << '\n';
		}
		expect(versionCheck.has_value(), "fixture sandbox version launch");
		gh_cli_transport identity{ *profile, *configuration, *fixtureProcess };
		const auto       wire   = compile_read_request(semantic_read_request{ .Server = server_contract::github_com, .Operation = read_operation::get_viewer_identity });
		const auto       viewer = identity.perform({ .Correlation = { .Parent = session, .ProfileRevision = profile->revision(), .Host = profile->host(), .Operation = read_operation::get_viewer_identity, .Page = 1 }, .Wire = *wire }, { });
		if (const auto* error = std::get_if<github_wire_error>(&viewer)) {
			std::cerr << "viewer failure " << static_cast<int>(error->Error.Failure) << '\n';
		}
		expect(std::holds_alternative<github_wire_success>(viewer), "fixture sandbox viewer launch");
		const auto normalized = normalize_observed_github_viewer(std::get<github_wire_success>(viewer).Response, server_contract::github_com);
		expect(normalized.has_value(), "fixture viewer normalized");

		constexpr application::git_protocol_v2_fetch_limits limits{ .MaximumWireBytes = 1048576, .MaximumPackBytes = 1048576, .MaximumProgressBytes = 1024, .MaximumPackets = 1024 };

		auto enterpriseCandidate        = cloud_candidate();
		enterpriseCandidate.Server      = application::github_server_contract::ghes_3_18_2022_11_28;
		enterpriseCandidate.Provenance  = github_profile_provenance::explicit_user;
		enterpriseCandidate.Hostname    = "ghe.example.invalid";
		enterpriseCandidate.RestRoot    = "https://ghe.example.invalid/api/v3";
		enterpriseCandidate.GraphqlRoot = "https://ghe.example.invalid/api/graphql";
		const auto enterpriseProfile    = validate_github_host_profile(enterpriseCandidate);
		expect(enterpriseProfile.has_value(), "synthetic GHES CLI profile validates");
		const auto enterpriseConfiguration = pin_gh_cli_configuration(*unpinnedConfiguration, enterpriseProfile->hostname(), "fixture");
		expect(enterpriseConfiguration.has_value(), "synthetic GHES exact account pin validates");
		const auto sparseOmitted = blob.toStdString() + "\n" + changedBlob.toStdString() + "\n" + secondaryBlob.toStdString() + "\n" + changedSecondaryBlob.toStdString() + "\n" + ancestor.toStdString() + "\n";
		// [[BPR-1496]]. Joined at the end of the contract; a failed expectation
		// on its thread ends the process, as `test_expectation.hpp` describes.
		auto probeDeadlines = std::async(std::launch::async, [&] { probe_deadline_course(executable, source, *profile, *enterpriseProfile, session, context, sparseOmitted); });
		expect(!make_gh_cli_git_smart_transport(*enterpriseProfile, *configuration, syntheticGit, session, context, [] { return true; }),
			   "Git helper authority refuses a different host pin before acquisition");

		for (const std::string host : { "tenant.ghe.com", "github.localhost" }) {
			auto hostedCandidate           = enterpriseCandidate;
			hostedCandidate.Hostname       = host;
			hostedCandidate.RestRoot       = "https://" + host + "/api/v3";
			hostedCandidate.GraphqlRoot    = "https://" + host + "/api/graphql";
			const auto hostedProfile       = validate_github_host_profile(hostedCandidate);
			const auto hostedConfiguration = pin_gh_cli_configuration(*unpinnedConfiguration, host, "fixture");
			expect(hostedProfile && hostedConfiguration, "stock-gh hosted hostname class is admitted explicitly");
			auto                hosted = make_gh_cli_git_smart_transport(*hostedProfile, *hostedConfiguration, syntheticGit, session, context, [] { return true; });
			recording_pack_sink correct{ core::git_hash_algorithm::sha1 };
			expect(hosted && application::acquire_git_protocol_v2_pack(**hosted, context, { }, correct, limits, { }) && correct.Finished,
				   "API and clone inherit the GitHub token family even when the BPR server contract is enterprise");
			auto       process    = make_github_cli_process_runner();
			const auto credential = acquire_gh_cli_credential(*process, *hostedConfiguration, { });
			const auto read       = compile_gh_cli_process_request(*hostedConfiguration, *hostedProfile,
																   { .Correlation = { .Parent = session, .ProfileRevision = hostedProfile->revision(), .Host = hostedProfile->host(), .Operation = read_operation::get_viewer_identity, .Page = 1U },
																	 .Wire        = *compile_read_request({ .Server = server_contract::ghes_3_18, .Operation = read_operation::get_viewer_identity }) });
			expect(credential && read, "host-family negative control compiles the actual API path");
			const auto wrongApi = process->run_credentialed(*read, *credential, cli_credential_environment::enterprise, { });
			expect(!wrongApi || wrongApi->ExitCode != 0, "wrong token family cannot authenticate the API fixture");
			QTemporaryDir helperTemporary{ QStringLiteral("/private/tmp/bpr-cli-git-XXXXXX") };
			expect(helperTemporary.isValid(), "helper negative owns a correctly constrained temporary root");
			const auto helperRoot = std::filesystem::canonical(helperTemporary.path().toStdString());
			std::filesystem::create_directories(helperRoot / "empty");
			const auto clone = compile_gh_cli_git_clone_request(*hostedConfiguration, *hostedProfile, context, context.Revision.Base, syntheticGit, helperRoot, 0U);
			expect(clone.has_value(), "host-family negative control compiles the actual clone path");
			const auto wrongClone = process->run_credentialed(*clone, *credential, cli_credential_environment::enterprise, { });
			expect(!wrongClone || wrongClone->ExitCode != 0, "wrong token family cannot authenticate the helper fixture");
		}
		for (const bool restarted : { false, true }) {
			static_cast<void>(restarted);
			auto qualifiedTransport = make_gh_cli_git_smart_transport(*enterpriseProfile, *enterpriseConfiguration, syntheticGit, session, context, [] { return true; });
			expect(qualifiedTransport.has_value(), "synthetic selected Git is admitted under exact authority");
			recording_pack_sink qualified{ core::git_hash_algorithm::sha1 };
			expect(application::acquire_git_protocol_v2_pack(**qualifiedTransport, context, { }, qualified, limits, { }).has_value() && qualified.Finished,
				   "newer Apple Git qualifies by required capabilities and operations across recreated authority");
		}
		for (const std::string_view banner : { "git version 2.49.0\n", "git version 2.54.0.windows.1\n", "git version 3.0.0 (future vendor)\n" }) {
			write(root / "git-version", banner);
			auto                qualifiedTransport = make_gh_cli_git_smart_transport(*enterpriseProfile, *enterpriseConfiguration, syntheticGit, session, context, [] { return true; });
			recording_pack_sink qualified{ core::git_hash_algorithm::sha1 };
			expect(application::acquire_git_protocol_v2_pack(**qualifiedTransport, context, { }, qualified, limits, { }).has_value() && qualified.Finished,
				   "minimum, upstream and other vendor versions require the same direct capability and object operation proof");
		}
		for (const std::string_view banner : { "git version 2.48.9\n", "git version 2.54\n", "git version 2.54.0junk\n", "git version 999999999999999999999.0.0\n", "unclassified fixture output\n" }) {
			write(root / "git-version", banner);
			auto                refusedTransport = make_gh_cli_git_smart_transport(*enterpriseProfile, *enterpriseConfiguration, syntheticGit, session, context, [] { return true; });
			recording_pack_sink refused{ core::git_hash_algorithm::sha1 };
			const auto          result = application::acquire_git_protocol_v2_pack(**refusedTransport, context, { }, refused, limits, { });
			const auto*         error  = result ? nullptr : std::get_if<application::git_smart_transport_error>(&result.error());
			expect(error && error->Step == application::git_smart_transport_step::git_qualification && refused.Received.empty(),
				   "older and malformed numeric Git versions cannot acquire objects");
		}
		write(root / "git-version", "git version 2.54.0 (Apple Git-157)\n");
		auto                       probeTransport = make_gh_cli_git_smart_transport(*enterpriseProfile, *enterpriseConfiguration, syntheticGit, session, context, [] { return true; });
		constexpr std::string_view completeHelp   = " --revision <rev>\n --bare\n --template <dir>\n --config <key>\n --filter <args>\n --depth <n>\n";
		for (const std::string_view missing : { "revision", "bare", "template", "config" }) {
			auto       incompleteHelp = std::string{ completeHelp };
			const auto position       = incompleteHelp.find(missing);
			incompleteHelp.replace(position, missing.size(), "unavailable");
			write(root / "git-help", incompleteHelp);
			recording_pack_sink refused{ core::git_hash_algorithm::sha1 };
			const auto          result = application::acquire_git_protocol_v2_pack(**probeTransport, context, { }, refused, limits, { });
			const auto*         error  = result ? nullptr : std::get_if<application::git_smart_transport_error>(&result.error());
			expect(error && error->Step == application::git_smart_transport_step::git_qualification && refused.Received.empty(), "every required clone capability is checked before acquisition");
		}
		auto sparseProbeContext            = context;
		sparseProbeContext.AcquisitionMode = application::git_smart_acquisition_mode::sparse_commit_trees;
		auto sparseProbeTransport          = make_gh_cli_git_smart_transport(*enterpriseProfile, *enterpriseConfiguration, syntheticGit, session, sparseProbeContext, [] { return true; });
		for (const std::string_view missing : { "depth", "filter" }) {
			auto       incompleteHelp = std::string{ completeHelp };
			const auto position       = incompleteHelp.find(missing);
			incompleteHelp.replace(position, missing.size(), "unavailable");
			write(root / "git-help", incompleteHelp);
			recording_pack_sink refused{ core::git_hash_algorithm::sha1 };
			const auto          result = application::acquire_git_protocol_v2_pack(**sparseProbeTransport, sparseProbeContext, { }, refused, limits, { });
			const auto*         error  = result ? nullptr : std::get_if<application::git_smart_transport_error>(&result.error());
			expect(error && error->Step == application::git_smart_transport_step::git_qualification && refused.Received.empty(), "sparse acquisition additionally requires depth and filter capabilities");
		}
		write(root / "git-help", completeHelp);
		write(root / "git-help-exit", "2");
		recording_pack_sink badHelpExit{ core::git_hash_algorithm::sha1 };
		expect(!application::acquire_git_protocol_v2_pack(**probeTransport, context, { }, badHelpExit, limits, { }) && badHelpExit.Received.empty(), "arbitrary nonzero help exit cannot qualify even with required tokens");
		for (const std::string_view exit : { "0", "129" }) {
			write(root / "git-help-exit", exit);
			recording_pack_sink qualified{ core::git_hash_algorithm::sha1 };
			expect(application::acquire_git_protocol_v2_pack(**probeTransport, context, { }, qualified, limits, { }).has_value() && qualified.Finished, "only completed success and documented help exit qualify");
		}
		std::filesystem::remove(root / "git-help");
		std::filesystem::remove(root / "git-help-exit");
		write(root / "overflow-git-help", "1");
		recording_pack_sink boundedHelp{ core::git_hash_algorithm::sha1 };
		const auto          overflowingHelp      = application::acquire_git_protocol_v2_pack(**probeTransport, context, { }, boundedHelp, limits, { });
		const auto*         overflowingHelpError = overflowingHelp ? nullptr : std::get_if<application::git_smart_transport_error>(&overflowingHelp.error());
		expect(overflowingHelpError && overflowingHelpError->Failure == application::git_smart_transport_failure::response_limit && overflowingHelpError->Step == application::git_smart_transport_step::git_capability_probe && boundedHelp.Received.empty(), "capability output has a strict 16 KiB bound and never publishes partial pack bytes");
		std::filesystem::remove(root / "overflow-git-help");
		// The capability probe's cancellation and deadline: probe_deadline_course.
		write(root / "fail-git-version", "1");
		auto                failedProbeTransport = make_gh_cli_git_smart_transport(*enterpriseProfile, *enterpriseConfiguration, syntheticGit, session, context, [] { return true; });
		recording_pack_sink failedProbeSink{ core::git_hash_algorithm::sha1 };
		const auto          failedProbe      = application::acquire_git_protocol_v2_pack(**failedProbeTransport, context, { }, failedProbeSink, limits, { });
		const auto*         failedProbeError = failedProbe ? nullptr : std::get_if<application::git_smart_transport_error>(&failedProbe.error());
		expect(failedProbeError && failedProbeError->Step == application::git_smart_transport_step::git_version && failedProbeSink.Received.empty(),
			   "failed executable probe is separate from successful unsupported banner");
		std::filesystem::remove(root / "fail-git-version");
		write(root / "git-version", "git version 2.50.1 (Apple Git-155)\n");
		recording_pack_sink retriedSink{ core::git_hash_algorithm::sha1 };
		expect(application::acquire_git_protocol_v2_pack(**failedProbeTransport, context, { }, retriedSink, limits, { }).has_value() && retriedSink.Finished,
			   "probe recovery retries the same exact authority without resetting profile state");
		auto                reopenedTransport = make_gh_cli_git_smart_transport(*enterpriseProfile, *enterpriseConfiguration, syntheticGit, session, context, [] { return true; });
		recording_pack_sink reopenedSink{ core::git_hash_algorithm::sha1 };
		expect(application::acquire_git_protocol_v2_pack(**reopenedTransport, context, { }, reopenedSink, limits, { }).has_value() && reopenedSink.Finished,
			   "recreated authority recovers with capabilities instead of exact version equality");

		auto transport = make_gh_cli_git_smart_transport(*profile, *configuration, "/usr/bin/git", session, context, [] { return true; });
		expect(transport.has_value(), "acquire");
		const application::git_smart_exact_blob_request blobRequest{ context, *core::parse_git_blob_oid(blob.toStdString()), 1024U };
		const auto                                      goodBlob = "{\"sha\":\"" + blob.toStdString() + "\",\"size\":24,\"encoding\":\"base64\",\"content\":\"" + QByteArray{ "complete local contents\n" }.toBase64().toStdString() + "\"}";
		// Git hash-object above independently supplies the expected identity.
		write(root / "blob-response", goodBlob);
		auto exact = (*transport)->read_exact_blob(blobRequest, { });
		expect(exact && exact->size() == 24U, "exact blob validated against local Git hash");
		for (const auto& bad : std::vector<std::string>{ "{}", "not json",
														 "{\"sha\":\"" + blob.toStdString() + "\",\"size\":1,\"encoding\":\"base64\",\"content\":\"eA==\"}",
														 "{\"sha\":\"" + blob.toStdString() + "\",\"size\":1025,\"encoding\":\"base64\",\"content\":\"\"}" }) {
			write(root / "blob-response", bad);
			expect(!(*transport)->read_exact_blob(blobRequest, { }), "malformed/oversize/hash mismatch blob refused");
		}
		write(root / "blob-response", "{\"sha\":\"" + blob.toStdString() + "\",\"size\":1025,\"encoding\":\"base64\",\"content\":\"\"}");
		const auto oversizedSize = (*transport)->read_exact_blob(blobRequest, { });
		expect(!oversizedSize && oversizedSize.error().Failure == application::git_smart_transport_failure::response_limit, "declared blob size above materialization bound reports response limit");
		write(root / "blob-response", "{\"size\":1025.5}");
		const auto fractionalSize = (*transport)->read_exact_blob(blobRequest, { });
		expect(!fractionalSize && fractionalSize.error().Failure == application::git_smart_transport_failure::malformed_response, "fractional blob size remains malformed");
		for (const auto& replacement : std::vector<std::pair<std::string, std::string>>{
				 { "base64", "utf-8" }, { blob.toStdString(), std::string(40U, 'a') }, { "Y29tcGxldGU", "!29tcGxldGU" }, { "24", "23" } }) {
			auto       bad = goodBlob;
			const auto at  = bad.find(replacement.first);
			expect(at != std::string::npos, "negative fixture replacement exists");
			bad.replace(at, replacement.first.size(), replacement.second);
			write(root / "blob-response", bad);
			expect(!(*transport)->read_exact_blob(blobRequest, { }), "encoding, SHA, base64 and size mismatches refuse");
		}
		write(root / "blob-response", std::string(8192U, 'x'));
		const auto largeResponse = (*transport)->read_exact_blob(blobRequest, { });
		expect(!largeResponse && largeResponse.error().Failure == application::git_smart_transport_failure::response_limit, "blob stdout quota enforced");
		write(root / "blob-response", goodBlob);
		auto wrongBlobContext = blobRequest;
		++wrongBlobContext.MaximumBytes;
		wrongBlobContext.Context.ApplicationSession = core::application_session_id{ 999 };
		expect(!(*transport)->read_exact_blob(wrongBlobContext, { }), "wrong blob context refused");
		unsigned   observations         = 0U;
		auto       changedConfiguration = make_gh_cli_git_smart_transport(*profile, *configuration, "/usr/bin/git", session, context,
																		  [&] { return ++observations < 3U; });
		const auto changedRead          = (*changedConfiguration)->read_exact_blob(blobRequest, { });
		expect(!changedRead && (*changedConfiguration)->revoked() && observations == 3U, "post-read configuration change discards blob and revokes");
		auto oversizedBlob         = blobRequest;
		oversizedBlob.MaximumBytes = application::maximum_git_exact_blob_bytes + 1U;
		expect(!(*transport)->read_exact_blob(oversizedBlob, { }), "oversize request refused");
		std::filesystem::remove(root / "blob-response");
		expect(!(*transport)->read_exact_blob(blobRequest, { }), "missing blob refused");
		write(root / "blob-response", goodBlob);
		write(root / "wait-blob", "1");
		{
			std::stop_source blobStop;
			std::jthread     cancelBlob{ [&] { std::this_thread::sleep_for(std::chrono::milliseconds{400}); blobStop.request_stop(); } };
			const auto       cancelledBlob = (*transport)->read_exact_blob(blobRequest, blobStop.get_token());
			expect(!cancelledBlob && cancelledBlob.error().Failure == application::git_smart_transport_failure::cancelled, "blob child cancelled and reaped");
		}
		std::filesystem::remove(root / "wait-blob");
		cold_open_course(root, *profile, *pin_gh_cli_configuration(*unpinnedConfiguration, "github.com", "fixture"), session, context, blob, changedBlob);
		pinned_account_course(root, *profile, *unpinnedConfiguration, session, context, blob);
		{
			// [[BPR-1327]]. A batch is one GraphQL read; each answer is checked
			// against its own object ID and a bad one does not spoil the rest.
			const auto                                       other = *core::parse_git_blob_oid(std::string(40U, 'b'));
			const application::git_smart_exact_blobs_request batch{ context, { *core::parse_git_blob_oid(blob.toStdString()), other }, 1024U };
			const auto                                       batchAnswer = [&](std::string_view aViewer) {
				return "{\"data\":{\"viewer\":" + std::string{ aViewer } + ",\"repository\":{\"b0\":{\"oid\":\"" + blob.toStdString()
					+ "\",\"byteSize\":24,\"isBinary\":false,\"isTruncated\":false,\"text\":\"complete local contents\\n\"},"
					+ "\"b1\":{\"oid\":\"" + std::string(40U, 'b') + "\",\"byteSize\":5,\"isBinary\":false,\"isTruncated\":false,\"text\":\"forge\"}}}}";
			};
			write(root / "graphql-response", batchAnswer(R"({"login":"fixture","databaseId":203})"));
			write(root / "graphql-expect",
				  "\"o0\":\"" + blob.toStdString() + "\"\n\"o1\":\"" + std::string(40U, 'b')
					  + "\"\noid:$o0\noid:$o1\n\"owner\":\n\"name\":\nviewer{login databaseId}\n");
			const auto read = (*transport)->read_exact_blobs(batch, { });
			expect(read.has_value(), "the batched read's body is one JSON object with a string query and an object of variables, "
									 "not an array holding one (GitHub answers an array HTTP 400) [[BPR-1359]]");
			expect(read && read->size() == 2U && (*read)[0] && (*read)[0]->size() == 24U && !(*read)[1],
				   "a batch returns the verified blob and leaves the one whose bytes do not hash to its ID absent; "
				   "its object IDs travel as variables, never in the query text");
			write(root / "graphql-expect", "\"o2\":\n");
			expect(!(*transport)->read_exact_blobs(batch, { }), "control: the child refuses a body without what it expects");
			std::filesystem::remove(root / "graphql-expect");
			// [[BPR-1370]]. The answer names its account, so the batch makes no
			// `gh api user` call: with every one of them failing it still reads.
			write(root / "fail-viewer", "1");
			const auto unobserved = (*transport)->read_exact_blobs(batch, { });
			std::filesystem::remove(root / "fail-viewer");
			expect(unobserved && (*unobserved)[0] && (*unobserved)[0]->size() == 24U,
				   "a batch makes no separate account observation: it reads while every gh api user call fails [[BPR-1370]]");
			for (const std::string_view unnamedViewer : { "null", R"({"login":"fixture"})", R"({"databaseId":203})", R"({"login":"","databaseId":203})",
														  R"({"login":"fixture","databaseId":203.5})", R"({"login":"fixture","databaseId":0})", R"({"login":"fixture","databaseId":"203"})" }) {
				write(root / "graphql-response", batchAnswer(unnamedViewer));
				const auto unnamed = (*transport)->read_exact_blobs(batch, { });
				expect(!unnamed && unnamed.error().Failure == application::git_smart_transport_failure::malformed_response && !(*transport)->revoked(),
					   "an answer that does not name its account exactly is refused whole, and does not revoke [[BPR-1370]]");
			}
			{
				auto anotherTransport = make_gh_cli_git_smart_transport(*profile, *configuration, "/usr/bin/git", session, context, [] { return true; });
				write(root / "graphql-response", batchAnswer(R"({"login":"fixture","databaseId":999})"));
				const auto switchedBatch = (*anotherTransport)->read_exact_blobs(batch, { });
				expect(!switchedBatch && switchedBatch.error().Failure == application::git_smart_transport_failure::authentication && (*anotherTransport)->revoked(),
					   "a batch read by another account is refused and revokes the transport [[BPR-1370]]");
			}
			write(root / "graphql-response", batchAnswer(R"({"login":"fixture","databaseId":203})"));
			for (const auto& bad : std::vector<std::string>{ "not json", "{}", "{\"data\":{\"repository\":null}}" }) {
				write(root / "graphql-response", bad);
				expect(!(*transport)->read_exact_blobs(batch, { }), "a malformed batch response is refused whole");
			}
			write(root / "graphql-response",
				  "{\"data\":{\"viewer\":{\"login\":\"fixture\",\"databaseId\":203},\"repository\":{\"b0\":{\"oid\":\"" + blob.toStdString()
					  + "\",\"byteSize\":24,\"isBinary\":false,\"isTruncated\":true,\"text\":\"complete local contents\\n\"},\"b1\":null}}}");
			const auto truncated = (*transport)->read_exact_blobs(batch, { });
			expect(truncated && !(*truncated)[0] && !(*truncated)[1], "truncated and missing objects are absent");
			auto oversized = batch;
			oversized.ExpectedBlobs.assign(application::maximum_git_exact_blob_batch + 1U, other);
			expect(!(*transport)->read_exact_blobs(oversized, { }), "a batch over the bound is refused");
			auto wrongContext                       = batch;
			wrongContext.Context.ApplicationSession = core::application_session_id{ 999 };
			expect(!(*transport)->read_exact_blobs(wrongContext, { }), "a batch for another context is refused");
			std::filesystem::remove(root / "graphql-response");
		}
		recording_pack_sink sink{ core::git_hash_algorithm::sha1 };
		auto                result = application::acquire_git_protocol_v2_pack(**transport, context, { }, sink, limits, { });
		if (!result) {
			if (const auto* error = std::get_if<application::git_smart_transport_error>(&result.error())) {
				std::cerr << "transport failure " << static_cast<int>(error->Failure) << '\n';
			}
		}
		expect(result.has_value() && sink.Finished && !sink.Received.empty(), "real bridge obeys application discovery/refs/sideband parser");
		const QByteArray pack{ reinterpret_cast<const char*>(sink.Received.data()), static_cast<qsizetype>(sink.Received.size()) };
		const auto       verify = root / "verify.git";
		git(root, { "init", "--bare", QString::fromStdString(verify.string()) });
		const auto verifyScope = "--git-dir=" + QString::fromStdString(verify.string());
		git(root, { verifyScope, "index-pack", "--strict", "--stdin" }, pack);
		for (const auto& [revision, expectedPrimary, expectedSecondary] : std::array<std::array<QByteArray, 3U>, 2U>{ { { base, "complete local contents", "secondary base contents" }, { head, "changed local contents", "secondary head contents" } } }) {
			expect(git(root, { verifyScope, "cat-file", "-p", QString::fromUtf8(revision) + ":file.txt" }) == expectedPrimary
					   && git(root, { verifyScope, "cat-file", "-p", QString::fromUtf8(revision) + ":secondary.txt" }) == expectedSecondary,
				   "strictly imported pack contains exact independently created contents for both files at both accepted endpoints");
		}
		expect(git(root, { verifyScope, "rev-parse", QString::fromUtf8(base) + ":file.txt" }) == blob
				   && git(root, { verifyScope, "rev-parse", QString::fromUtf8(head) + ":file.txt" }) == changedBlob
				   && git(root, { verifyScope, "rev-parse", QString::fromUtf8(base) + ":secondary.txt" }) == secondaryBlob
				   && git(root, { verifyScope, "rev-parse", QString::fromUtf8(head) + ":secondary.txt" }) == changedSecondaryBlob,
			   "each imported file preserves its independently generated exact blob identity");
		write(root / "sparse-omitted", sparseOmitted);
		write(root / "version", "gh version 2.101.0 (fixture)\n");
		auto sparseContext                  = context;
		sparseContext.AcquisitionMode       = application::git_smart_acquisition_mode::sparse_commit_trees;
		auto                sparseTransport = make_gh_cli_git_smart_transport(*profile, *configuration, "/usr/bin/git", session, sparseContext, [] { return true; });
		recording_pack_sink sparseSink{ core::git_hash_algorithm::sha1 };
		const auto          sparseResult = application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, sparseSink, limits, { });
		expect(sparseResult && sparseSink.Finished, "sparse bridge emits bounded pack");
		const auto sparseVerify = root / "sparse-verify.git";
		git(root, { "init", "--bare", QString::fromStdString(sparseVerify.string()) });
		const auto       sparseScope = "--git-dir=" + QString::fromStdString(sparseVerify.string());
		const QByteArray sparsePack{ reinterpret_cast<const char*>(sparseSink.Received.data()), static_cast<qsizetype>(sparseSink.Received.size()) };
		git(root, { sparseScope, "index-pack", "--stdin" }, sparsePack);
		expect(git(root, { sparseScope, "cat-file", "-t", head }) == "commit", "sparse pack contains exact head");
		expect(git(root, { sparseScope, "cat-file", "-t", tree }) == "tree", "sparse pack contains root tree");
		const auto inventory = git(root, { sparseScope, "cat-file", "--batch-all-objects", "--batch-check=%(objecttype)" });
		expect(!inventory.contains("blob") && inventory.count("commit") == 2, "sparse pack excludes blobs and retains exact wants only");
		{
			// RFC-BPR-0089. The chain's trees: a deeper sparse clone under the
			// same qualification and identity checks, kept for local reads.
			write(root / "chain-omitted", blob.toStdString() + "\n" + changedBlob.toStdString() + "\n" + secondaryBlob.toStdString() + "\n" + changedSecondaryBlob.toStdString() + "\n");
			const auto commitOf = [](const QString& aHex) { return *core::parse_git_commit_oid(aHex.toStdString()); };
			auto       held     = std::vector{ commitOf(ancestor), commitOf(base), commitOf(head) };
			std::ranges::sort(held);
			const auto chain = application::git_smart_chain_request{ .Context = sparseContext, .Head = commitOf(head), .Depth = 3U, .Commits = held };
			auto       store = (*sparseTransport)->acquire_chain_trees(chain, { });
			expect(store && *store && (*store)->holds(commitOf(ancestor)) && (*store)->holds(commitOf(head)), "the chain's commits are cloned, trees only, and held");
			{
				QTemporaryDir cloneTemporary{ QStringLiteral("/private/tmp/bpr-cli-git-XXXXXX") };
				const auto    cloneRoot = std::filesystem::canonical(cloneTemporary.path().toStdString());
				const auto    deep      = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 3U);
				const auto    tooDeep   = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 252U);
				const auto    completeDeep
					= compile_gh_cli_git_clone_request(*configuration, *profile, context, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 3U);
				expect(deep && std::ranges::find(deep->Arguments, std::string{ "--depth=3" }) != deep->Arguments.end()
						   && std::ranges::find(deep->Arguments, std::string{ "--filter=blob:none" }) != deep->Arguments.end() && !tooDeep && !completeDeep,
					   "the chain clone asks for its depth without blobs; beyond 251 generations, or for a complete review, it is refused");
			}
			const auto diff = (*store)->changed_entries(commitOf(base), commitOf(head), { });
			expect(diff && diff->size() == 2U && diff->front().Change == 'M' && diff->front().Right && diff->front().Right->Path == "file.txt"
					   && core::canonical_hex(diff->front().Right->Object).view() == changedBlob.toStdString() && diff->front().Left
					   && core::canonical_hex(diff->front().Left->Object).view() == blob.toStdString(),
				   "a commit's own change is the store's raw tree diff, read without a blob");
			const auto same = (*store)->changed_entries(commitOf(ancestor), commitOf(base), { });
			expect(same && same->empty(), "a commit that changes nothing changes no path");
			const auto found = (*store)->find_blob_at_path(commitOf(head), "secondary.txt", { });
			expect(found && *found && core::canonical_hex(**found).view() == changedSecondaryBlob.toStdString(), "a path's blob is read from the held tree");
			const auto absent = (*store)->find_blob_at_path(commitOf(head), "absent.txt", { });
			expect(absent && !*absent, "an absent path answers none, without fetching");
			expect(!(*store)->find_blob_at_path(commitOf(head), "two\nlines", { }) && !(*store)->changed_entries(commitOf(head), *core::parse_git_commit_oid(std::string(40U, 'f')), { }),
				   "a path that is not one line, or a commit the store does not hold, is refused");
			auto shallow  = chain;
			shallow.Depth = 1U;
			expect(!(*sparseTransport)->acquire_chain_trees(shallow, { }), "a chain request of one generation is refused");
			auto complete                    = chain;
			complete.Context.AcquisitionMode = application::git_smart_acquisition_mode::complete_closure;
			expect(!(*sparseTransport)->acquire_chain_trees(complete, { }), "a complete review never asks for the chain");
			write(root / "chain-omitted", blob.toStdString() + "\n" + ancestor.toStdString() + "\n");
			const auto missing = (*sparseTransport)->acquire_chain_trees(chain, { });
			expect(!missing && missing.error().Failure == application::git_smart_transport_failure::response_limit,
				   "a chain commit the clone did not bring refuses the store");
			// [[BPR-2247]]. A reviewed head the chain clone did not bring (a
			// force push left it behind, or it is past the depth) is fetched
			// by its SHA into a second store the first borrows.
			write(root / "chain-omitted", ancestor.toStdString() + "\n");
			// The one-generation clone by SHA brings the commit (the fixture's
			// sparse clones otherwise leave it out).
			write(root / "sparse-omitted", blob.toStdString() + "\n" + changedBlob.toStdString() + "\n");
			auto outside       = chain;
			outside.Outside    = commitOf(ancestor);
			const auto fetched = (*sparseTransport)->acquire_chain_trees(outside, { });
			expect(fetched && *fetched && (*fetched)->holds(commitOf(ancestor)) && (*fetched)->holds(commitOf(head)), "the commit outside the chain is fetched by its SHA and held");
			const auto across = fetched && *fetched ? (*fetched)->changed_entries(commitOf(ancestor), commitOf(head), { }) : decltype((*fetched)->changed_entries(commitOf(ancestor), commitOf(head), { })){ };
			expect(fetched && *fetched && across && across->size() == 2U, "the fetched commit is compared with the head in the one store");
			auto elsewhere    = chain;
			elsewhere.Outside = commitOf(base);
			const auto other  = (*sparseTransport)->acquire_chain_trees(elsewhere, { });
			expect(!other && other.error().Failure == application::git_smart_transport_failure::response_limit,
				   "only the commit named outside is fetched by its SHA; another missing commit still refuses the store");
			write(root / "sparse-omitted", sparseOmitted);
			std::filesystem::remove(root / "chain-omitted");
		}
		{
			// [[BPR-2290]]. A complete acquisition takes a commit the linked
			// clone holds from it, with no clone, token or API process, and
			// leaves out what the cache's haves reach. A commit the clone lacks
			// is cloned borrowing it, so the host sends only what it lacks.
			const auto commitOf    = [](const QString& aHex) { return *core::parse_git_commit_oid(aHex.toStdString()); };
			const auto linkedClone = [&](const std::string& aName, const QByteArray& aTip) {
				const auto path = std::filesystem::canonical(root) / aName;
				git(root, { "init", "--quiet", QString::fromStdString(path.string()) });
				git(root, { scope, "pack-objects", "--revs", "--quiet", QString::fromStdString((path / ".git" / "objects" / "pack" / "pack").string()) }, aTip + "\n");
				git(root, { "--git-dir=" + QString::fromStdString((path / ".git").string()), "update-ref", "refs/heads/main", QString::fromUtf8(aTip) });
				return path;
			};
			const auto have     = application::git_protocol_v2_have{ .Cache = context.Authority.Cache, .Commit = commitOf(base), .CatalogVisible = true, .ObjectVerified = true };
			const auto received = [&](const recording_pack_sink& aSink, const std::string& aName) {
				const auto checkRepository = root / aName;
				git(root, { "init", "--bare", "--quiet", QString::fromStdString(checkRepository.string()) });
				const auto checkScope = "--git-dir=" + QString::fromStdString(checkRepository.string());
				git(root, { checkScope, "index-pack", "--stdin" }, QByteArray{ reinterpret_cast<const char*>(aSink.Received.data()), static_cast<qsizetype>(aSink.Received.size()) });
				return git(root, { checkScope, "cat-file", "--batch-all-objects", "--batch-check=%(objectname)" });
			};
			{
				const auto linked          = linkedClone("linked-head", head);
				auto       linkedContext   = context;
				linkedContext.HistoryClone = linked;
				launch_counter launches{ root };
				auto           linkedTransport = make_gh_cli_git_smart_transport(*profile, *configuration, "/usr/bin/git", session, linkedContext, [] { return true; });
				expect(linkedTransport && (*linkedTransport)->uses_history_clone() && !(*linkedTransport)->negotiates_history_haves(),
					   "a validated linked clone bounds the CLI acquisition; local pack haves do not bound the upstream clone");
				recording_pack_sink linkedSink{ core::git_hash_algorithm::sha1 };
				const auto          linkedResult = application::acquire_git_protocol_v2_historical_pack(**linkedTransport, linkedContext, commitOf(head), std::span{ &have, 1U }, linkedSink, limits, { });
				expect(linkedResult && linkedSink.Finished && (*linkedTransport)->last_fetch_source() == application::git_smart_fetch_source::linked_clone,
					   "a commit the linked clone holds is read from it");
				expect(launches.take() == 0U, "linked local objects need no further gh process");
				const auto objects = received(linkedSink, "linked-verify.git");
				expect(objects.contains(head) && objects.contains(tree) && objects.contains(changedBlob) && !objects.contains(base) && !objects.contains(blob) && !objects.contains(ancestor),
					   "the pack holds what the head adds to the cache's have, not the history");
				auto shallow = std::ofstream{ linked / ".git" / "shallow" };
				shallow << base.toStdString() << '\n';
				shallow.close();
				auto shallowTransport = make_gh_cli_git_smart_transport(*profile, *configuration, "/usr/bin/git", session, linkedContext, [] { return true; });
				expect(shallowTransport && !(*shallowTransport)->uses_history_clone(),
					   "a shallow linked clone does not authorize a bounded complete acquisition");
				recording_pack_sink shallowSink{ core::git_hash_algorithm::sha1 };
				const auto          shallowResult = application::acquire_git_protocol_v2_historical_pack(**shallowTransport, linkedContext, commitOf(head), std::span{ &have, 1U }, shallowSink, limits, { });
				expect(shallowResult && (*shallowTransport)->last_fetch_source() == application::git_smart_fetch_source::host,
					   "a shallow linked clone is not read: its history stops at its boundary");
			}
			{
				const auto linked          = linkedClone("linked-base", base);
				auto       linkedContext   = context;
				linkedContext.HistoryClone = linked;
				const auto before          = git(root, { "--git-dir=" + QString::fromStdString((linked / ".git").string()), "count-objects", "-v" });
				// Git's `clone --revision` names a commit the source advertises.
				git(root, { scope, "update-ref", QString::fromUtf8(git(root, { scope, "symbolic-ref", "HEAD" })), head });
				auto                borrowedTransport = make_gh_cli_git_smart_transport(*profile, *configuration, "/usr/bin/git", session, linkedContext, [] { return true; });
				recording_pack_sink borrowedSink{ core::git_hash_algorithm::sha1 };
				const auto          borrowedResult = application::acquire_git_protocol_v2_historical_pack(**borrowedTransport, linkedContext, commitOf(head), std::span{ &have, 1U }, borrowedSink, limits, { });
				if (!borrowedResult) {
					const auto* error = std::get_if<application::git_smart_transport_error>(&borrowedResult.error());
					std::cerr << "borrowed failure " << (error ? static_cast<int>(error->Failure) : -1) << " step " << (error ? static_cast<int>(error->Step) : -1) << '\n';
				}
				expect(borrowedResult && borrowedSink.Finished && (*borrowedTransport)->last_fetch_source() == application::git_smart_fetch_source::host,
					   "a commit the linked clone lacks is cloned from the host, borrowing the clone");
				const auto objects = received(borrowedSink, "borrowed-verify.git");
				expect(objects.contains(head) && objects.contains(changedBlob) && !objects.contains(base) && !objects.contains(blob), "the borrowed clone's pack also leaves out what the have reaches");
				expect(git(root, { "--git-dir=" + QString::fromStdString((linked / ".git").string()), "count-objects", "-v" }) == before, "nothing is written to the linked clone");
				QTemporaryDir cloneTemporary{ QStringLiteral("/private/tmp/bpr-cli-git-XXXXXX") };
				const auto    cloneRoot = std::filesystem::canonical(cloneTemporary.path().toStdString());
				const auto    whole     = compile_gh_cli_git_clone_request(*configuration, *profile, linkedContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 1U, gh_cli_clone_content::trees, linked);
				const auto    sparse    = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 1U, gh_cli_clone_content::trees, linked);
				expect(whole && std::ranges::find(whole->Arguments, "--reference=" + linked.string()) != whole->Arguments.end() && !sparse,
					   "a complete clone borrows the linked clone; a sparse clone with a depth never does");
			}
		}
		{
			// [[BPR-1873]]. An agent workspace's delta: a clone of the head
			// that borrows the reviewer's linked clone, so only what the clone
			// lacks is received; the pack handed on holds exactly that, and the
			// clone is not written. The fake runs real Git for this clone.
			const auto commitOf = [](const QString& aHex) { return *core::parse_git_commit_oid(aHex.toStdString()); };
			const auto reviewer = std::filesystem::canonical(root) / "reviewer";
			git(root, { "init", "--quiet", QString::fromStdString(reviewer.string()) });
			const auto reviewerScope = "--git-dir=" + QString::fromStdString((reviewer / ".git").string());
			git(root, { scope, "pack-objects", "--revs", "--quiet", QString::fromStdString((reviewer / ".git" / "objects" / "pack" / "pack").string()) }, base + "\n");
			git(root, { reviewerScope, "update-ref", "refs/heads/main", base });
			const auto reviewerFiles = [&reviewer] {
				auto files = std::map<std::string, std::string>{ };
				for (const auto& entry : std::filesystem::recursive_directory_iterator{ reviewer }) {
					if (entry.is_regular_file()) {
						std::ifstream input{ entry.path(), std::ios::binary };
						files.emplace(entry.path().generic_string(), std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } });
					}
				}
				return files;
			};
			const auto before = reviewerFiles();
			// Git's `clone --revision` names a commit the source advertises, as
			// GitHub advertises a pull request's head; the fixture's default
			// branch points at the head while the delta is cloned.
			const auto defaultBranch = git(root, { scope, "symbolic-ref", "HEAD" });
			git(root, { scope, "update-ref", QString::fromUtf8(defaultBranch), head });
			const auto request = application::git_smart_workspace_delta_request{ .Context = sparseContext, .Head = commitOf(head), .Clone = reviewer };
			{
				QTemporaryDir cloneTemporary{ QStringLiteral("/private/tmp/bpr-cli-git-XXXXXX") };
				const auto    cloneRoot = std::filesystem::canonical(cloneTemporary.path().toStdString());
				const auto    delta     = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 0U,
																		   gh_cli_clone_content::delta, reviewer);
				const auto    deep      = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 1U,
																		   gh_cli_clone_content::delta, reviewer);
				const auto    complete  = compile_gh_cli_git_clone_request(*configuration, *profile, context, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 0U,
																		   gh_cli_clone_content::delta, reviewer);
				const auto    relative  = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 0U,
																		   gh_cli_clone_content::delta, "reviewer");
				const auto    borrowed  = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 1U,
																		   gh_cli_clone_content::trees, reviewer);
				const auto    has       = [](const auto& aRequest, std::string_view aPrefix) {
					return std::ranges::any_of(aRequest->Arguments, [aPrefix](const std::string& aArgument) { return aArgument.starts_with(aPrefix); });
				};
				expect(delta && has(delta, "--reference=" + reviewer.string()) && !has(delta, "--depth") && !has(delta, "--filter") && !deep && !complete && !relative
						   && !borrowed,
					   "the delta clone borrows the linked clone with no depth and no filter; with a depth, for a complete review, a relative clone, or on a trees clone, it is refused");
				// AC6: no clone takes a head's blobs without its history.
				for (const auto depth : { 1U, 3U, 251U }) {
					const auto trees = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, depth);
					expect(trees && has(trees, "--depth=") && has(trees, "--filter=blob:none"), "every clone with a depth leaves the blobs out");
				}
				const auto whole = compile_gh_cli_git_clone_request(*configuration, *profile, context, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 1U);
				expect(whole && !has(whole, "--depth") && !has(whole, "--reference"), "a complete review's clone takes the whole history, as before");
			}
			auto acquired = (*sparseTransport)->acquire_workspace_delta(request, { });
			if (!acquired) {
				std::cerr << "delta failure " << static_cast<int>(acquired.error().Failure) << " step " << static_cast<int>(acquired.error().Step) << '\n';
			}
			expect(acquired && *acquired && (*acquired)->head() == commitOf(head), "what the clone lacks of the head is acquired through the sparse lease");
			const auto deltaPack = (*acquired)->pack();
			expect(deltaPack.is_absolute() && std::filesystem::file_size(deltaPack) == (*acquired)->pack_bytes()
					   && (std::filesystem::status(deltaPack).permissions() & (std::filesystem::perms::group_all | std::filesystem::perms::others_all))
						   == std::filesystem::perms::none,
				   "the delta is one owner-private pack of the size it states");
			const auto    store = deltaPack.parent_path() / "clone-0.git";
			std::ifstream alternates{ store / "objects" / "info" / "alternates" };
			auto          borrowedObjects = std::string{ };
			std::getline(alternates, borrowedObjects);
			expect(std::filesystem::path{ borrowedObjects } == reviewer / ".git" / "objects", "the private store borrows the linked clone's objects");
			QFile packFile{ QString::fromStdString(deltaPack.string()) };
			expect(packFile.open(QIODevice::ReadOnly), "the delta pack can be read");
			const auto deltaBytes  = packFile.readAll();
			const auto deltaVerify = root / "delta-verify.git";
			git(root, { "init", "--bare", QString::fromStdString(deltaVerify.string()) });
			const auto deltaScope = "--git-dir=" + QString::fromStdString(deltaVerify.string());
			git(root, { deltaScope, "index-pack", "--stdin" }, deltaBytes);
			const auto deltaInventory = git(root, { deltaScope, "cat-file", "--batch-all-objects", "--batch-check=%(objectname) %(objecttype)" });
			auto       received       = QStringList{ };
			for (const auto& line : deltaInventory.split('\n')) {
				received << QString::fromUtf8(line);
			}
			received.sort();
			auto expected = QStringList{ QString::fromUtf8(head + " commit"), QString::fromUtf8(tree + " tree"), QString::fromUtf8(changedBlob + " blob"),
										 QString::fromUtf8(changedSecondaryBlob + " blob") };
			expected.sort();
			expect(received == expected, "AC1: the self-contained pack holds exactly the head's new commit, tree and blobs, and nothing the clone holds");
			expect(git(root, { deltaScope, "cat-file", "-p", QString::fromUtf8(head) + ":file.txt" }) == "changed local contents",
				   "the head's changed file is in the delta");
			expect(reviewerFiles() == before, "AC1: the linked clone's refs, objects and configuration are byte-identical before and after");
			auto completeRequest    = request;
			completeRequest.Context = context;
			expect(!(*sparseTransport)->acquire_workspace_delta(completeRequest, { }), "a complete review never asks for a delta");
			auto relativeRequest  = request;
			relativeRequest.Clone = "reviewer";
			expect(!(*sparseTransport)->acquire_workspace_delta(relativeRequest, { }), "a clone that is not an absolute folder is refused");
			auto absentRequest  = request;
			absentRequest.Clone = reviewer.parent_path() / "absent-clone";
			const auto absent   = (*sparseTransport)->acquire_workspace_delta(absentRequest, { });
			expect(!absent && absent.error().Failure == application::git_smart_transport_failure::invalid_request, "a clone folder that does not exist is refused");
			acquired = std::unexpected{ application::git_smart_transport_error{ } };
			expect(!std::filesystem::exists(deltaPack), "the delta's pack goes with it");
			// AC7: a clone that stopped at the per-file limit is a size wall,
			// whether the kernel ends the process or Git exits non-zero.
			for (const auto* mode : { "overflow", "limit-exit" }) {
				write(root / mode, "1");
				const auto walled = (*sparseTransport)->acquire_workspace_delta(request, { });
				std::filesystem::remove(root / mode);
				expect(!walled && walled.error().Failure == application::git_smart_transport_failure::response_limit
						   && walled.error().Step == application::git_smart_transport_step::clone,
					   "a delta over the per-file limit is reported as a size limit at the clone, never as unreadable");
			}
			// [[BPR-2497]], owner 2026-12-03: "transport failure 1, step 9".
			// Real Git removes the clone it was writing when `index-pack` dies,
			// so no oversize file is left: the wall is still a size wall, and
			// Git's words are kept by class. A cut connection is a network
			// failure, not an unreadable head.
			for (const auto& [mode, expectedFailure, expectedGit] : std::array{
					 std::tuple{ "limit-removed", application::git_smart_transport_failure::response_limit, core::git_clone_error::pack_not_stored },
					 std::tuple{ "connection-cut", application::git_smart_transport_failure::network, core::git_clone_error::connection },
				 }) {
				write(root / mode, "1");
				const auto refused = (*sparseTransport)->acquire_workspace_delta(request, { });
				std::filesystem::remove(root / mode);
				expect(!refused && refused.error().Failure == expectedFailure && refused.error().Step == application::git_smart_transport_step::clone
						   && refused.error().GitError == expectedGit,
					   "a clone Git ended with only its words is classified by them, and its class is kept for the log");
			}
			{
				// The owner's case, with real Git under the runner's real
				// per-file limit: the clone lacks everything since its own
				// commit, here one incompressible 40 MiB file. Git's
				// `index-pack` is stopped by the limit and Git removes its clone.
				// Incompressible and the same on every run: xorshift64.
				auto state = std::uint64_t{ 0x9E3779B97F4A7C15U };
				auto large = QByteArray(40 * 1024 * 1024, '\0');
				for (auto& byte : large) {
					state ^= state << 13U;
					state ^= state >> 7U;
					state ^= state << 17U;
					byte = static_cast<char>(state & 0xFFU);
				}
				const auto largeBlob = git(root, { scope, "hash-object", "-w", "--stdin" }, large);
				const auto largeTree = git(root, { scope, "mktree" }, "100644 blob " + changedBlob + "\tfile.txt\n100644 blob " + largeBlob + "\tlarge.bin\n");
				const auto largeHead = git(root, { scope, "commit-tree", largeTree, "-p", head }, "large\n");
				git(root, { scope, "update-ref", QString::fromUtf8(defaultBranch), largeHead });
				auto largeRequest = request;
				largeRequest.Head = commitOf(largeHead);
				const auto walled = (*sparseTransport)->acquire_workspace_delta(largeRequest, { });
				// [[BPR-2498]], owner 2026-12-03: "At least give me the option to
				// fetch without limits manually to repair it". [[BPR-2499]], owner
				// the same day: "A fetch isn't the same as changing the actual
				// checked out code tree, it's just adding stuff to the .git folder
				// which should be fine". The reviewer's Fetch the full head runs
				// on the kept clone's runner, real Git, no per-file limit, and adds
				// what the clone lacks to the clone's own object store, named by
				// refs/bpr/pull/17/head; nothing else of the clone changes.
				const auto linkedFull  = std::filesystem::canonical(root) / "linked-full";
				const auto linkedText  = QString::fromStdString(linkedFull.string());
				const auto linkedScope = "--git-dir=" + QString::fromStdString((linkedFull / ".git").string());
				git(root, { "init", "--quiet", linkedText });
				git(root, { scope, "pack-objects", "--revs", "--quiet", QString::fromStdString((linkedFull / ".git" / "objects" / "pack" / "pack").string()) }, base + "\n");
				git(root, { linkedScope, "update-ref", "refs/heads/main", base });
				git(root, { linkedScope, "update-ref", "refs/remotes/origin/main", base });
				git(root, { linkedScope, "symbolic-ref", "HEAD", "refs/heads/main" });
				git(root, { "-C", linkedText, "read-tree", "-u", "--reset", "HEAD" });
				// The reviewer's own edits, a hook that would say it ran, and a
				// configuration that would log every ref update.
				write(linkedFull / "file.txt", "the reviewer's own edit\n");
				write(linkedFull / "untracked.txt", "the reviewer's own file\n");
				const auto hookRan = std::filesystem::canonical(root) / "hook-ran";
				write(linkedFull / ".git" / "hooks" / "reference-transaction", "#!/bin/sh\ntouch '" + hookRan.string() + "'\n");
				std::filesystem::permissions(linkedFull / ".git" / "hooks" / "reference-transaction", std::filesystem::perms::owner_all);
				git(root, { "-C", linkedText, "config", "core.logAllRefUpdates", "always" });
				const auto hookTarget = linkedFull / ".git" / "hooks" / "reference-transaction";
				// Everything but the objects and BetterPullReview's own refs.
				const auto linkedFiles = [&linkedFull] {
					auto files = std::map<std::string, std::string>{ };
					for (const auto& entry : std::filesystem::recursive_directory_iterator{ linkedFull }) {
						const auto relative = std::filesystem::relative(entry.path(), linkedFull).generic_string();
						if (entry.is_regular_file() && !relative.starts_with(".git/objects/") && !relative.starts_with(".git/refs/bpr/")) {
							std::ifstream input{ entry.path(), std::ios::binary };
							files.emplace(relative, std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } });
						}
					}
					return files;
				};
				const auto objectCount   = [&root, &linkedScope] { return git(root, { linkedScope, "count-objects", "-v" }); };
				const auto linkedBefore  = linkedFiles();
				const auto objectsBefore = objectCount();
				const auto bprRef        = linkedFull / ".git" / "refs" / "bpr" / "pull" / "17" / "head";
				auto       intoLinked    = application::git_smart_linked_clone_fetch_request{ .Context = sparseContext, .Head = commitOf(largeHead), .Clone = linkedFull };
				{
					std::stop_source stopped;
					stopped.request_stop();
					const auto cancelled = (*sparseTransport)->fetch_into_linked_clone(intoLinked, stopped.get_token());
					expect(!cancelled && cancelled.error().Failure == application::git_smart_transport_failure::cancelled, "a stopped fetch of the full head is cancelled");
					expect(linkedFiles() == linkedBefore && objectCount() == objectsBefore && !std::filesystem::exists(bprRef), "and writes nothing to the clone");
				}
				{
					// A lock another Git command holds is refused as busy, before
					// anything is fetched or written, and is never removed.
					for (const auto& lock : { bprRef.string() + ".lock", (linkedFull / ".git" / "packed-refs.lock").string() }) {
						std::filesystem::create_directories(std::filesystem::path{ lock }.parent_path());
						write(lock, "");
						const auto busy = (*sparseTransport)->fetch_into_linked_clone(intoLinked, { });
						if (busy || busy.error().Failure != application::git_smart_transport_failure::clone_busy) {
							std::cerr << "busy failure " << (busy ? -1 : static_cast<int>(busy.error().Failure)) << " step " << (busy ? -1 : static_cast<int>(busy.error().Step)) << '\n';
						}
						expect(!busy && busy.error().Failure == application::git_smart_transport_failure::clone_busy && busy.error().Step == application::git_smart_transport_step::local_store,
							   "a clone another Git command holds a lock in is busy");
						expect(std::filesystem::exists(lock) && objectCount() == objectsBefore && !std::filesystem::exists(bprRef), "the lock is kept and nothing is written");
						std::filesystem::remove(lock);
					}
				}
				{
					// A clone that cannot take the head: shallow, partial, or a
					// folder inside it rather than its top.
					write(linkedFull / ".git" / "shallow", base.toStdString() + "\n");
					const auto shallow = (*sparseTransport)->fetch_into_linked_clone(intoLinked, { });
					std::filesystem::remove(linkedFull / ".git" / "shallow");
					expect(!shallow && shallow.error().Failure == application::git_smart_transport_failure::clone_unsuitable, "a shallow clone cannot take the head");
					const auto config = linkedFull / ".git" / "config";
					auto       saved  = std::string{ };
					{
						std::ifstream input{ config, std::ios::binary };
						saved = std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
					}
					git(root, { "-C", linkedText, "config", "extensions.partialclone", "origin" });
					const auto partial = (*sparseTransport)->fetch_into_linked_clone(intoLinked, { });
					write(config, saved);
					expect(!partial && partial.error().Failure == application::git_smart_transport_failure::clone_unsuitable, "nor can a partial clone");
					std::filesystem::create_directory(linkedFull / "inner");
					auto inner        = intoLinked;
					inner.Clone       = linkedFull / "inner";
					const auto inside = (*sparseTransport)->fetch_into_linked_clone(inner, { });
					std::filesystem::remove(linkedFull / "inner");
					expect(!inside && inside.error().Failure == application::git_smart_transport_failure::clone_unsuitable, "nor a folder that is not a clone's top");
					expect(linkedFiles() == linkedBefore && objectCount() == objectsBefore && !std::filesystem::exists(bprRef), "none of them writes anything");
				}
				{
					const auto full = (*sparseTransport)->fetch_into_linked_clone(intoLinked, { });
					if (!full) {
						std::cerr << "linked fetch failure " << static_cast<int>(full.error().Failure) << " step " << static_cast<int>(full.error().Step) << '\n';
					}
					expect(full.has_value(), "without the limit, the head over it is fetched into the linked clone");
					expect(git(root, { linkedScope, "rev-parse", "refs/bpr/pull/17/head" }) == largeHead && git(root, { linkedScope, "cat-file", "-t", largeBlob }) == "blob"
							   && git(root, { linkedScope, "cat-file", "-t", largeHead + "^{tree}" }) == "tree",
						   "the clone holds the head, its tree and the 40 MiB file, named by its private ref");
					git(root, { linkedScope, "fsck", "--connectivity-only", "--no-dangling" });
					auto packBytes = std::uintmax_t{ 0U };
					for (const auto& entry : std::filesystem::directory_iterator{ linkedFull / ".git" / "objects" / "pack" }) {
						expect(!entry.path().filename().string().starts_with("tmp_bpr_"), "no staged part is left");
						if (entry.path().extension() == ".pack") {
							packBytes = std::max(packBytes, entry.file_size());
						}
					}
					expect(packBytes > 40U * 1024U * 1024U, "one pack in the clone holds what it lacked, larger than the per-file limit");
					expect(linkedFiles() == linkedBefore, "the working tree, index, HEAD, branches, remote-tracking refs and configuration are byte-identical");
					expect(git(root, { linkedScope, "rev-parse", "HEAD" }) == base && git(root, { linkedScope, "rev-parse", "refs/remotes/origin/main" }) == base
							   && git(root, { linkedScope, "symbolic-ref", "HEAD" }) == "refs/heads/main",
						   "HEAD, the branch and the remote-tracking ref still name the base");
					expect(!std::filesystem::exists(hookRan) && !std::filesystem::exists(linkedFull / ".git" / "logs" / "refs" / "bpr") && !std::filesystem::exists(linkedFull / ".git" / "gc.pid"),
						   "no hook ran, no reflog was written and no maintenance started");
					expect(std::filesystem::exists(hookTarget), "the clone's hook is left as it was");
					// Again, once the clone holds the head: nothing to fetch, and
					// the ref still names it.
					const auto again = (*sparseTransport)->fetch_into_linked_clone(intoLinked, { });
					expect(again.has_value() && git(root, { linkedScope, "rev-parse", "refs/bpr/pull/17/head" }) == largeHead, "a head the clone holds is named again");
				}
				git(root, { scope, "update-ref", QString::fromUtf8(defaultBranch), head });
				// Later clones copy the source whole, under the same limit.
				const auto largeHex = largeBlob.toStdString();
				expect(std::filesystem::remove(source / "objects" / largeHex.substr(0U, 2U) / largeHex.substr(2U)), "the large object is removed from the source");
				expect(!walled && walled.error().Failure == application::git_smart_transport_failure::response_limit
						   && walled.error().Step == application::git_smart_transport_step::clone,
					   "a delta larger than the per-file limit, cut off by real Git, is a size limit, never transport failure 1");
				// The runner's own sampler may see the pack first; otherwise only
				// Git's words say what happened.
				expect(!walled
						   && (walled.error().GitError == core::git_clone_error::pack_not_stored || walled.error().GitError == core::git_clone_error::none),
					   "and Git's words, when they decide it, are classified as a pack Git could not store");
			}
			expect(reviewerFiles() == before, "and the clone is still untouched");
			{
				// [[BPR-1879]]. The clone BetterPullReview keeps: every object,
				// no checkout, made in a temporary root under the sparse lease and
				// moved whole into the profile's folder; later questions borrow it
				// and fetch only what it lacks. The fake runs real Git.
				QTemporaryDir profileTemporary{ QStringLiteral("/private/tmp/bpr-kept-XXXXXX") };
				const auto    profileRoot = std::filesystem::canonical(profileTemporary.path().toStdString());
				const auto    keptRoot    = profileRoot / "agent-clones-v1";
				const auto    kept        = keptRoot / "github.com-42";
				{
					QTemporaryDir cloneTemporary{ QStringLiteral("/private/tmp/bpr-cli-git-XXXXXX") };
					const auto    cloneRoot = std::filesystem::canonical(cloneTemporary.path().toStdString());
					const auto    whole     = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 0U, gh_cli_clone_content::managed);
					const auto    deep      = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 1U, gh_cli_clone_content::managed);
					const auto    borrowed  = compile_gh_cli_git_clone_request(*configuration, *profile, sparseContext, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 0U, gh_cli_clone_content::managed, reviewer);
					const auto    complete  = compile_gh_cli_git_clone_request(*configuration, *profile, context, commitOf(head), "/usr/bin/git", cloneRoot, 0U, 0U, gh_cli_clone_content::managed);
					const auto    has       = [](const auto& aRequest, std::string_view aPrefix) {
						return std::ranges::any_of(aRequest->Arguments, [aPrefix](const std::string& aArgument) { return aArgument.starts_with(aPrefix); });
					};
					expect(whole && has(whole, "--no-checkout") && !has(whole, "--bare") && !has(whole, "--depth") && !has(whole, "--filter") && !has(whole, "--revision")
							   && !has(whole, "--reference") && !deep && !borrowed && !complete,
						   "the kept clone takes every object with no checkout, depth, filter, revision or reference; any of those, or a complete review, is refused");
				}
				// The kept clone is made while the default branch is at the base,
				// so the pull request's head is what it lacks later.
				git(root, { scope, "update-ref", QString::fromUtf8(defaultBranch), base });
				auto       reported = std::atomic_uint64_t{ 0U };
				auto       largest  = std::atomic_uint64_t{ 0U };
				auto       reports  = std::atomic_size_t{ 0U };
				const auto progress = [&reported, &largest, &reports](const std::uint64_t aBytes) {
					reported = aBytes;
					largest  = std::max<std::uint64_t>(largest, aBytes);
					++reports;
				};
				// Owner decision 2026-11-05: no limit. The fake writes 40 MiB, past
				// a sparse read's 32 MiB per file, over about two seconds first.
				write(root / "large-kept", "1");
				auto keptRequest = application::git_smart_managed_clone_request{ .Context = sparseContext, .Destination = kept };
				auto made        = (*sparseTransport)->acquire_managed_clone(keptRequest, progress, { });
				std::filesystem::remove(root / "large-kept");
				if (!made) {
					std::cerr << "kept clone failure " << static_cast<int>(made.error().Failure) << " step " << static_cast<int>(made.error().Step) << '\n';
				}
				expect(made.has_value(), "AC1: the kept clone is made through the sparse lease");
				auto names = std::vector<std::string>{ };
				for (const auto& entry : std::filesystem::directory_iterator{ kept }) {
					names.push_back(entry.path().filename().string());
				}
				expect(names == std::vector<std::string>{ ".git" }, "it is a clone with no files checked out");
				auto isPrivate = (std::filesystem::status(keptRoot).permissions() & (std::filesystem::perms::group_all | std::filesystem::perms::others_all)) == std::filesystem::perms::none;
				for (const auto& entry : std::filesystem::recursive_directory_iterator{ kept }) {
					isPrivate = isPrivate && !entry.is_symlink()
						&& (entry.symlink_status().permissions() & (std::filesystem::perms::group_all | std::filesystem::perms::others_all)) == std::filesystem::perms::none;
				}
				expect(isPrivate, "the kept clone and its folder are owner-private, as the purge inventory requires");
				const auto keptScope = "--git-dir=" + QString::fromStdString((kept / ".git").string());
				expect(git(root, { keptScope, "cat-file", "-t", base }) == "commit" && git(root, { keptScope, "cat-file", "-p", base + ":file.txt" }) == "complete local contents",
					   "every object of the default branch is present, blobs included");
				if (largest < 40U * 1024U * 1024U || reports < 3U) {
					std::cerr << "kept progress largest=" << largest << " reports=" << reports << '\n';
				}
				expect(reported > 0U && reports >= 3U && largest >= 40U * 1024U * 1024U,
					   "no byte limit stops it, and bytes received keep being reported while it runs, past 32 MiB");
				const auto again = (*sparseTransport)->acquire_managed_clone(keptRequest, progress, { });
				expect(!again && again.error().Failure == application::git_smart_transport_failure::invalid_request, "a kept clone is made once: an existing folder is never replaced");
				auto completeKept    = keptRequest;
				completeKept.Context = context;
				expect(!(*sparseTransport)->acquire_managed_clone(completeKept, progress, { }), "a complete review keeps no clone");
				// AC2: a later question borrows it and fetches only the deltas.
				git(root, { scope, "update-ref", QString::fromUtf8(defaultBranch), head });
				auto keptDelta = (*sparseTransport)->acquire_workspace_delta(application::git_smart_workspace_delta_request{ .Context = sparseContext, .Head = commitOf(head), .Clone = kept }, { });
				expect(keptDelta && *keptDelta, "a later question fetches what the kept clone lacks");
				if (keptDelta && *keptDelta) {
					QFile keptPack{ QString::fromStdString((*keptDelta)->pack().string()) };
					expect(keptPack.open(QIODevice::ReadOnly), "the kept clone's delta can be read");
					const auto keptVerify = root / "kept-verify.git";
					git(root, { "init", "--bare", QString::fromStdString(keptVerify.string()) });
					const auto keptVerifyScope = "--git-dir=" + QString::fromStdString(keptVerify.string());
					git(root, { keptVerifyScope, "index-pack", "--stdin" }, keptPack.readAll());
					auto keptReceived = QStringList{ };
					for (const auto& line : git(root, { keptVerifyScope, "cat-file", "--batch-all-objects", "--batch-check=%(objectname) %(objecttype)" }).split('\n')) {
						keptReceived << QString::fromUtf8(line);
					}
					keptReceived.sort();
					expect(keptReceived == expected, "AC2: only the pull request's new objects are fetched, nothing the kept clone holds");
					std::filesystem::remove_all(keptVerify);
				}
				{
					// [[BPR-1884]]. The kept clone's maintenance fetch: the pull
					// request's head and base, whichever it lacks, never the
					// default branch, into a store that borrows it, then added to
					// it whole and named by refs/bpr/pull/N/*.
					const auto folderFiles = [](const std::filesystem::path& aFolder) {
						auto files = std::map<std::string, std::string>{ };
						for (const auto& entry : std::filesystem::recursive_directory_iterator{ aFolder }) {
							if (entry.is_regular_file()) {
								std::ifstream input{ entry.path(), std::ios::binary };
								files.emplace(entry.path().generic_string(), std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } });
							}
						}
						return files;
					};
					const auto refresh   = application::git_smart_managed_clone_refresh_request{ .Context = sparseContext, .Clone = kept };
					const auto unfetched = folderFiles(kept);
					// AC3: a failed or cancelled fetch leaves the clone as it was,
					// and the question's delta still works.
					write(root / "fail-clone", "1");
					const auto failed = (*sparseTransport)->refresh_managed_clone(refresh, { });
					std::filesystem::remove(root / "fail-clone");
					expect(!failed && folderFiles(kept) == unfetched, "AC3: a maintenance fetch that fails leaves the kept clone byte-identical");
					auto early = std::stop_source{ };
					early.request_stop();
					const auto stopped = (*sparseTransport)->refresh_managed_clone(refresh, early.get_token());
					expect(!stopped && stopped.error().Failure == application::git_smart_transport_failure::cancelled && folderFiles(kept) == unfetched,
						   "AC3: a cancelled maintenance fetch is a cancel and leaves the kept clone byte-identical");
					auto stillDelta = (*sparseTransport)->acquire_workspace_delta(application::git_smart_workspace_delta_request{ .Context = sparseContext, .Head = commitOf(head), .Clone = kept }, { });
					if (!stillDelta) {
						std::cerr << "still delta failure " << static_cast<int>(stillDelta.error().Failure) << " step " << static_cast<int>(stillDelta.error().Step) << " git "
								  << static_cast<int>(stillDelta.error().GitError) << '\n';
					} else if (!*stillDelta) {
						std::cerr << "still delta succeeded with no delta\n";
					}
					expect(stillDelta && *stillDelta, "AC3: after a failed maintenance fetch the question still gets its delta");
					stillDelta = std::unexpected{ application::git_smart_transport_error{ } };
					// AC2: a reviewer-linked clone is refused and untouched.
					const auto linked = (*sparseTransport)->refresh_managed_clone({ .Context = sparseContext, .Clone = reviewer }, { });
					expect(!linked && linked.error().Failure == application::git_smart_transport_failure::invalid_request && reviewerFiles() == before,
						   "AC2: a reviewer-linked clone is never fetched into; its refs, objects and configuration are byte-identical");
					const auto stray = keptRoot / "not-a-kept-clone";
					std::filesystem::create_directories(stray);
					const auto bare = (*sparseTransport)->refresh_managed_clone({ .Context = sparseContext, .Clone = stray }, { });
					expect(!bare && bare.error().Failure == application::git_smart_transport_failure::invalid_request, "a folder that is not a kept clone is refused");
					std::filesystem::remove_all(stray);
					// AC1: the fetch brings the head into the kept clone.
					const auto refreshed = (*sparseTransport)->refresh_managed_clone(refresh, { });
					if (!refreshed) {
						std::cerr << "refresh failure " << static_cast<int>(refreshed.error().Failure) << " step " << static_cast<int>(refreshed.error().Step) << '\n';
					}
					expect(refreshed.has_value(), "AC1: the kept clone is brought up to the pull request through the sparse lease");
					expect(git(root, { keptScope, "cat-file", "-t", head }) == "commit" && git(root, { keptScope, "cat-file", "-p", head + ":file.txt" }) == "changed local contents",
						   "the head and its files are in the kept clone");
					const auto named = git(root, { keptScope, "for-each-ref", "--format=%(refname:lstrip=-1) %(objectname)", "refs/bpr/pull/" });
					expect(named.contains("head " + head) && named.contains("base " + base), "refs/bpr/pull/N/head and base name the pull request's commits");
					auto packsPrivate = true;
					for (const auto& entry : std::filesystem::directory_iterator{ kept / ".git" / "objects" / "pack" }) {
						packsPrivate = packsPrivate && !entry.path().filename().string().starts_with("tmp_bpr_")
							&& (entry.symlink_status().permissions() & (std::filesystem::perms::group_all | std::filesystem::perms::others_all)) == std::filesystem::perms::none;
					}
					expect(packsPrivate, "the added pack is owner-private and no staged file is left");
					expect(git(root, { keptScope, "rev-list", "--objects", "--missing=print", head }).contains("?") == false, "every object of the head is present in the kept clone");
					// A clone already current is not fetched into again: with the
					// clone refused, the maintenance still succeeds.
					write(root / "fail-clone", "1");
					const auto current = (*sparseTransport)->refresh_managed_clone(refresh, { });
					std::filesystem::remove(root / "fail-clone");
					expect(current.has_value(), "a kept clone that holds the head and base fetches nothing");
					// AC1: the upstream advances; the next question's delta is only
					// what is newer than the update.
					const auto newerBlob = git(root, { scope, "hash-object", "-w", "--stdin" }, "newer contents");
					const auto newerTree = git(root, { scope, "mktree" }, "100644 blob " + newerBlob + "\tfile.txt\n");
					const auto newer     = git(root, { scope, "commit-tree", newerTree, "-p", head }, "newer\n");
					git(root, { scope, "update-ref", QString::fromUtf8(defaultBranch), newer });
					auto newerDelta = (*sparseTransport)->acquire_workspace_delta(application::git_smart_workspace_delta_request{ .Context = sparseContext, .Head = commitOf(newer), .Clone = kept }, { });
					expect(newerDelta && *newerDelta, "the next question's delta is fetched against the updated clone");
					if (newerDelta && *newerDelta) {
						QFile newerPack{ QString::fromStdString((*newerDelta)->pack().string()) };
						expect(newerPack.open(QIODevice::ReadOnly), "the newer delta can be read");
						const auto newerVerify = root / "newer-verify.git";
						git(root, { "init", "--bare", QString::fromStdString(newerVerify.string()) });
						const auto newerScope = "--git-dir=" + QString::fromStdString(newerVerify.string());
						git(root, { newerScope, "index-pack", "--stdin" }, newerPack.readAll());
						auto newerReceived = QStringList{ };
						for (const auto& line : git(root, { newerScope, "cat-file", "--batch-all-objects", "--batch-check=%(objectname) %(objecttype)" }).split('\n')) {
							newerReceived << QString::fromUtf8(line);
						}
						newerReceived.sort();
						auto newerExpected = QStringList{ QString::fromUtf8(newer + " commit"), QString::fromUtf8(newerTree + " tree"), QString::fromUtf8(newerBlob + " blob") };
						newerExpected.sort();
						expect(newerReceived == newerExpected, "AC1: the next delta holds only the commits newer than the update, nothing the clone already had");
						std::filesystem::remove_all(newerVerify);
					}
					newerDelta = std::unexpected{ application::git_smart_transport_error{ } };
					git(root, { scope, "update-ref", QString::fromUtf8(defaultBranch), head });
				}
				// Cancel stops the download and leaves nothing behind.
				const auto cancelled = keptRoot / "github.com-43";
				write(root / "wait-clone", "1");
				auto stop    = std::stop_source{ };
				auto stopper = std::jthread{ [&stop] {
					std::this_thread::sleep_for(std::chrono::milliseconds{ 1500 });
					stop.request_stop();
				} };
				const auto started = std::chrono::steady_clock::now();
				const auto stopped = (*sparseTransport)->acquire_managed_clone({ .Context = sparseContext, .Destination = cancelled }, progress, stop.get_token());
				std::filesystem::remove(root / "wait-clone");
				expect(!stopped && stopped.error().Failure == application::git_smart_transport_failure::cancelled && !std::filesystem::exists(cancelled)
						   && std::chrono::steady_clock::now() - started < std::chrono::seconds{ 9 },
					   "AC1: Cancel stops the download promptly and nothing is left in the profile");
				// Cancel at any stage: before it starts, and during qualification.
				auto early = std::stop_source{ };
				early.request_stop();
				const auto unstarted = (*sparseTransport)->acquire_managed_clone({ .Context = sparseContext, .Destination = cancelled }, progress, early.get_token());
				expect(!unstarted && unstarted.error().Failure == application::git_smart_transport_failure::cancelled && !std::filesystem::exists(cancelled), "a stop before it starts is a cancel");
				auto soon        = std::stop_source{ };
				auto soonStopper = std::jthread{ [&soon] {
					std::this_thread::sleep_for(std::chrono::milliseconds{ 30 });
					soon.request_stop();
				} };
				const auto quickly = (*sparseTransport)->acquire_managed_clone({ .Context = sparseContext, .Destination = cancelled }, progress, soon.get_token());
				expect(!quickly && quickly.error().Failure == application::git_smart_transport_failure::cancelled && !std::filesystem::exists(cancelled),
					   "a stop during its first steps is a cancel, and nothing is left");
			}
			git(root, { scope, "update-ref", "-d", QString::fromUtf8(defaultBranch) });
		}
		const auto expectCliRefusal = [&](std::string_view aWhy, application::git_smart_transport_step aStep, application::git_smart_transport_failure aFailure) {
			change_fixture_gh(root);
			// The sandboxed fake cannot record calls, so a viewer read or clone
			// reached before refusal would fail and change the reported step.
			write(root / "fail-viewer", "1");
			write(root / "fail-clone", "1");
			recording_pack_sink refused{ core::git_hash_algorithm::sha1 };
			const auto          refusal = application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, refused, limits, { });
			const auto*         error   = refusal ? nullptr : std::get_if<application::git_smart_transport_error>(&refusal.error());
			std::filesystem::remove(root / "fail-viewer");
			std::filesystem::remove(root / "fail-clone");
			expect(error && error->Step == aStep && error->Failure == aFailure && refused.Received.empty() && !refused.Finished,
				   std::string{ "refused gh keeps its typed boundary before any viewer read or remote acquisition: " } + std::string{ aWhy });
		};
		for (const std::string_view banner : { "gh version 2.95.9 (fixture)\n", "gh version 2.96\n", "gh version 2.101.0junk\n",
											   "gh version 99999999999999999999.0.0\n", "gh 2.101.0\n", "unclassified fixture output\n" }) {
			write(root / "version", banner);
			expectCliRefusal(banner, application::git_smart_transport_step::cli_qualification, application::git_smart_transport_failure::unavailable);
		}
		for (const std::string_view banner : { "gh version 2.96.0 (fixture)\n", "gh version 2.101.0 (2026-09-15)\n", "gh version 2.120.0 (2027-03-01)\n",
											   "gh version 3.0.0 (future)\n", "gh version 2.130.1-rc.1\n" }) {
			write(root / "version", banner);
			change_fixture_gh(root);
			recording_pack_sink admitted{ core::git_hash_algorithm::sha1 };
			expect(application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, admitted, limits, { }).has_value() && admitted.Finished,
				   "the minimum, the owner's 2.101.0 and newer or later-major gh are admitted once their operations are proven");
		}
		write(root / "version", "gh version 2.120.0 (fixture)\n");
		for (const auto& [topic, help] : std::array<std::pair<std::string_view, std::string_view>, 9U>{ {
				 { "api", "FLAGS\n      --hostname string\n  -i, --include\n      --input file\n  -X, --method string\n" },
				 { "api", "FLAGS\n  -H, --header key:value\n  -i, --include\n      --input file\n  -X, --method string\n" },
				 { "api", "FLAGS\n  -H, --header key:value\n      --hostname string\n      --input file\n  -X, --method string\n" },
				 { "api", "FLAGS\n  -H, --header key:value\n      --hostname string\n  -i, --include\n  -X, --method string\n" },
				 { "api", "FLAGS\n  -H, --header key:value\n      --hostname string\n  -i, --include\n      --input file\n" },
				 { "repo-clone", "USAGE\n  gh repo clone <repository> [<directory>]\n      --no-upstream\n" },
				 { "repo-clone", "USAGE\n  gh repo clone <repository> [<directory>] [-- <gitflags>...]\n" },
				 { "auth-git-credential", "USAGE\n  gh auth login [flags]\n" },
				 { "auth-git-credential", "" },
			 } }) {
			write(root / ("gh-help-" + std::string{ topic }), help);
			expectCliRefusal(topic, application::git_smart_transport_step::cli_qualification, application::git_smart_transport_failure::unavailable);
			std::filesystem::remove(root / ("gh-help-" + std::string{ topic }));
		}
		write(root / "gh-help-exit", "1");
		expectCliRefusal("nonzero help exit", application::git_smart_transport_step::cli_capability_probe, application::git_smart_transport_failure::unavailable);
		std::filesystem::remove(root / "gh-help-exit");
		write(root / "stderr-gh-help", "1");
		expectCliRefusal("help on standard error", application::git_smart_transport_step::cli_capability_probe, application::git_smart_transport_failure::unavailable);
		std::filesystem::remove(root / "stderr-gh-help");
		write(root / "overflow-gh-help", "1");
		expectCliRefusal("oversized help", application::git_smart_transport_step::cli_capability_probe, application::git_smart_transport_failure::response_limit);
		std::filesystem::remove(root / "overflow-gh-help");
		// A running gh probe's cancellation, its help deadline and the repaired
		// retry through the same authority: probe_deadline_course.
		recording_pack_sink repairedSink{ core::git_hash_algorithm::sha1 };
		expect(application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, repairedSink, limits, { }).has_value() && repairedSink.Finished,
			   "after the refused help probes, gh qualifies again through the same exact authority");
		write(root / "version", "gh version 2.101.0 (fixture)\n");
		write(root / "missing-sparse", "1");
		recording_pack_sink missingSparseSink{ core::git_hash_algorithm::sha1 };
		expect(!application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, missingSparseSink, limits, { }) && missingSparseSink.Received.empty(), "missing sparse commit/tree refuses before consumer");
		std::filesystem::remove(root / "missing-sparse");
		write(root / "missing-sparse-tree", tree.toStdString());
		recording_pack_sink missingTreeSink{ core::git_hash_algorithm::sha1 };
		expect(!application::acquire_git_protocol_v2_pack(**sparseTransport, sparseContext, { }, missingTreeSink, limits, { }) && missingTreeSink.Received.empty(), "missing exact root tree refuses before consumer");
		std::filesystem::remove(root / "missing-sparse-tree");
		expect(!(*sparseTransport)->discover({ context }, { }), "complete request cannot reuse sparse authority");
		const application::detail::git_protocol_v2_capabilities capabilities{ .ObjectFormat = core::git_hash_algorithm::sha1, .LsRefs = true, .Fetch = true };
		auto                                                    request = application::detail::make_git_protocol_v2_fetch_request(context, capabilities, { });
		expect(request.has_value(), "fetch request");
		for (const auto field : { 0U, 1U, 2U, 3U }) {
			auto staleContext = context;
			switch (field) {
			case 0U: staleContext.Authority.Account = core::github_account_id{ 999U }; break;
			case 1U: staleContext.Authority.Host = core::git_host_id{ 999U }; break;
			case 2U: staleContext.Revision.Head = oid<core::git_commit_oid>(99U); break;
			case 3U: staleContext.Revision.Source.Snapshot = core::provider_snapshot_id{ 999U }; break;
			default: expect(false, "known stale authority field"); break;
			}
			recording_pack_sink refused{ core::git_hash_algorithm::sha1 };
			const auto          staleResult = application::acquire_git_protocol_v2_pack(**transport, staleContext, { }, refused, limits, { });
			expect(!staleResult && refused.Received.empty() && !refused.Finished, "qualification cannot widen account, host, accepted head or source-observation authority");
		}
		discard     consumer;
		auto        wrong    = *request;
		const auto  baseText = base.toStdString();
		const auto  headText = head.toStdString();
		std::string wrongText{ reinterpret_cast<const char*>(wrong.data()), wrong.size() };
		wrongText.replace(wrongText.find(baseText), baseText.size(), headText);
		const auto wrongSpan = std::as_bytes(std::span{ wrongText.data(), wrongText.size() });
		auto       denied    = (*transport)->fetch({ context, wrongSpan, 1048576 }, consumer, { });
		expect(!denied && denied.error().Failure == application::git_smart_transport_failure::invalid_request && consumer.Calls == 0, "duplicate/reordered current wants refused before child");
		auto limited = (*transport)->fetch({ context, *request, 32 }, consumer, { });
		expect(!limited && limited.error().Failure == application::git_smart_transport_failure::response_limit && consumer.Calls == 0, "wire budget refuses before consumer");
		write(root / "fail-viewer", "1");
		auto failed = (*transport)->fetch({ context, *request, 1048576 }, consumer, { });
		expect(!failed && failed.error().Failure == application::git_smart_transport_failure::network, "viewer transport failure is not account mismatch: a gh exit with no answer reads as network ([[BPR-2502]])");
		expect(failed.error().Step == application::git_smart_transport_step::identity_before, "viewer refusal is distinguished from clone and version qualification");
		std::filesystem::remove(root / "fail-viewer");
		write(root / "fail-clone", "1");
		auto cloneFailure = (*transport)->fetch({ context, *request, 1048576 }, consumer, { });
		expect(!cloneFailure && cloneFailure.error().Failure == application::git_smart_transport_failure::unavailable
				   && cloneFailure.error().Step == application::git_smart_transport_step::clone,
			   "nonzero clone failure keeps its step without retaining stderr");
		std::filesystem::remove(root / "fail-clone");
		write(root / "overflow", "1");
		auto overflow = (*transport)->fetch({ context, *request, 1048576 }, consumer, { });
		expect(!overflow && overflow.error().Failure == application::git_smart_transport_failure::response_limit, "kernel file ceiling maps to response limit");
		std::filesystem::remove(root / "overflow");
		write(root / "wait-clone", "1");
		std::stop_source stop;
		std::jthread     cancel{ [&] {std::this_thread::sleep_for(std::chrono::milliseconds{400});stop.request_stop(); } };
		const auto       started   = std::chrono::steady_clock::now();
		auto             cancelled = (*transport)->fetch({ context, *request, 1048576 }, consumer, stop.get_token());
		expect(!cancelled && cancelled.error().Failure == application::git_smart_transport_failure::cancelled && std::chrono::steady_clock::now() - started < std::chrono::seconds{ 3 }, "running clone cancellation is bounded and reaped");
		std::filesystem::remove(root / "wait-clone");
		write(root / "switch-viewer", "1");
		auto       blobAuthority = make_gh_cli_git_smart_transport(*profile, *configuration, "/usr/bin/git", session, context, [] { return true; });
		const auto wrongAccount  = (*blobAuthority)->read_exact_blob(blobRequest, { });
		expect(!wrongAccount && wrongAccount.error().Failure == application::git_smart_transport_failure::authentication && (*blobAuthority)->revoked(), "blob read rejects and revokes switched account");
		auto switched = (*transport)->fetch({ context, *request, 1048576 }, consumer, { });
		expect(!switched && switched.error().Failure == application::git_smart_transport_failure::authentication && (*transport)->revoked(), "account mismatch revokes");
		auto revoked = (*transport)->discover({ context }, { });
		expect(!revoked && revoked.error().Failure == application::git_smart_transport_failure::cancelled, "revocation persists");
		probeDeadlines.get();
		std::cout << "bridge contract passed: complete pack, strict index, closed wants, bounds, viewer errors and revocation\n";
	}
}
int main(int argc, char** argv)
try {
	QCoreApplication app{ argc, argv };
	if (std::filesystem::path{ argv[0] }.filename() == "gh") {
		return fake_gh(QCoreApplication::arguments());
	}
	if (std::filesystem::path{ argv[0] }.filename() == "git") {
		return fake_git(QCoreApplication::arguments());
	}
	contract();
	return 0;
} catch (...) {
	return bpr::tests::failing_exit();
}
