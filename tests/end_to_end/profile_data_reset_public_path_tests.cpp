// [[BPR-1602]]. Settings › Storage & privacy › Troubleshooting on the real
// profile desktop: each reset closes the profile's windows, removes exactly
// its stores before any store reopens, and reopens the profile on Home with a
// notice; what it keeps is the same file; sign-in stores and logs are never
// touched; an unacknowledged destructive reset does nothing; a profile whose
// comparison history is damaged fails to start and opens again with a cache
// reset run before its stores.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../sqlite_contract/platform_test_support.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/adapters/sqlite/agent_setup_store.hpp"
#include "bpr/adapters/sqlite/review_tour_store.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/qt/profile_data_reset_views.hpp"
#include "bpr/qt/settings_window.hpp"
#include "private_data_root.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QElapsedTimer>
#include <QPointer>
#include <QPushButton>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QThread>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>

#if !defined(_WIN32)
	#include <fcntl.h>
	#include <sys/stat.h>
	#include <unistd.h>
#endif

namespace {
	using namespace bpr;
	using reset  = core::profile_data_reset;
	namespace fs = std::filesystem;
	using bpr::tests::expect;

	void until(const std::function<bool()>& aCondition, const char* aMessage, const int aMilliseconds = 30000)
	{
		QElapsedTimer timer;
		timer.start();
		while (!aCondition() && timer.elapsed() < aMilliseconds) {
			QApplication::processEvents();
			QThread::msleep(2);
		}
		expect(aCondition(), aMessage);
	}

	/// Every diagnostic log file, by its path under the root.
	auto log_files(const fs::path& aRoot) -> std::set<std::string>
	{
		std::set<std::string> found;
		if (fs::exists(aRoot / "logs")) {
			for (const auto& item : fs::directory_iterator{ aRoot / "logs" }) {
				if (item.is_regular_file()) {
					found.insert(fs::relative(item.path(), aRoot).generic_string());
				}
			}
		}
		return found;
	}

	/// Native volume/object identity, or nothing when the file is absent.
	auto identity(const fs::path& aPath) -> std::optional<tests::sqlite_contract::file_identity>
	{
		const auto found = tests::sqlite_contract::identity_of(aPath);
		expect(found.has_value() || !fs::exists(aPath), "native identity is readable for each existing store");
		return found;
	}

	auto identities(const fs::path& aRoot, const std::set<std::string>& aStores) -> std::map<std::string, std::optional<tests::sqlite_contract::file_identity>>
	{
		std::map<std::string, std::optional<tests::sqlite_contract::file_identity>> found;
		for (const auto& store : aStores) {
			found.emplace(store, identity(aRoot / "state/v1" / (store + ".sqlite3")));
		}
		return found;
	}

#if !defined(_WIN32)
	struct held_store_file
	{
		explicit held_store_file(const fs::path& aPath)
			: Descriptor{ ::open(aPath.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC) }
		{
			expect(Descriptor >= 0, "fixture retains the original removed store");
		}
		~held_store_file()
		{
			if (Descriptor >= 0) {
				static_cast<void>(::close(Descriptor));
			}
		}
		held_store_file(const held_store_file&)                    = delete;
		auto operator=(const held_store_file&) -> held_store_file& = delete;
		held_store_file(held_store_file&& aOther) noexcept
			: Descriptor{ std::exchange(aOther.Descriptor, -1) }
		{
		}
		auto operator=(held_store_file&&) -> held_store_file& = delete;
		auto status() const -> struct stat
		{
			struct stat observed{ };
			expect(::fstat(Descriptor, &observed) == 0, "retained store metadata is readable");
			return observed;
		} auto unlinked() const -> bool { return status().st_nlink == 0; }
		int    Descriptor = -1;
	};

	auto hold_removed_stores(const fs::path& aRoot, const std::map<std::string, std::optional<tests::sqlite_contract::file_identity>>& aBefore)
		-> std::map<std::string, held_store_file>
	{
		std::map<std::string, held_store_file> held;
		for (const auto& [store, storeIdentity] : aBefore) {
			if (storeIdentity) {
				auto [position, inserted] = held.try_emplace(store, aRoot / "state/v1" / (store + ".sqlite3"));
				const auto observed       = position->second.status();
				expect(inserted && S_ISREG(observed.st_mode) && observed.st_nlink == 1
						   && tests::sqlite_contract::file_identity{ static_cast<std::uint64_t>(observed.st_dev), static_cast<std::uint64_t>(observed.st_ino) } == *storeIdentity,
					   "retained descriptor names the exact original private store");
			}
		}
		return held;
	}
#endif

	auto cache_stores() -> std::set<std::string>
	{
		return { "epoch-catalog", "markdown-images", "review-overviews" };
	}
	auto settings_stores() -> std::set<std::string>
	{
		return { "appearance-settings", "workbench-settings", "diagnostic-preferences", "window-restoration" };
	}
	auto review_stores() -> std::set<std::string>
	{
		return { "review-ledger", "review-tours", "review-cycles", "review-mutation-recovery" };
	}
	/// [[BPR-2308]]. The first review store the profile holds, after making
	/// the tours store, as a draft's target makes it, when it holds none: the
	/// profile made the retired cycles store at start, and makes no other
	/// review store until a review needs one.
	auto review_store(const fs::path& aRoot) -> fs::path
	{
		const auto first = [&aRoot]() -> fs::path {
			for (const auto& name : review_stores()) {
				if (fs::exists(aRoot / "state/v1" / (name + ".sqlite3"))) {
					return aRoot / "state/v1" / (name + ".sqlite3");
				}
			}
			return { };
		};
		if (first().empty()) {
			// The store opens its file at its first read.
			const auto store = adapters::sqlite::make_review_tour_store(aRoot, core::bpr_profile_id{ 1U });
			expect(store != nullptr && store->targets({ }).has_value(), "the tours store is made for the review reset");
		}
		return first();
	}
	auto kept_stores() -> std::set<std::string>
	{
		return { "review-queue", "remembered-connections", "device-bindings", "profile-registry" };
	}

	struct course
	{
		std::unique_ptr<app::profile_desktop> Desktop;
		fs::path                              Root;
		core::bpr_profile_id                  Profile = core::default_bpr_profile_id;

		auto runtime() const -> app::github_application* { return Desktop->runtime(Profile); }
		auto window() const -> qt::workbench_window*
		{
			auto* const owner = runtime();
			return owner && !owner->windows().empty() ? owner->window(owner->windows().front()) : nullptr;
		}

		/// Confirms `aReset` in the real Settings and waits for the profile to
		/// reopen on a new runtime with the reset's notice.
		void reset_from_settings(const core::profile_data_reset_selection aReset, const QString& aNotice)
		{
			const auto  beforeAddress = reinterpret_cast<std::uintptr_t>(runtime());
			const auto  beforeContext = runtime()->windows().front();
			auto* const shown         = window();
			expect(shown != nullptr, "the profile has a window");
			const auto retiredWindow = QPointer<qt::workbench_window>{ shown };
			shown->open_settings(qt::settings_page::storage_and_privacy);
			auto* const panel = shown->profile_reset_panel_widget();
			expect(panel != nullptr && panel->isVisibleTo(shown->settings()), "Clear local data is on Storage & privacy in the real Settings");
			// [[BPR-2377]]. Check each category, as a person would, then Clear….
			expect(panel->checked().empty() && !panel->clear_button()->isEnabled(), "nothing is checked when Settings opens");
			for (const auto each : core::profile_data_reset_categories) {
				if (aReset.contains(each) && panel->check_box(each)->isEnabled() && !panel->check_box(each)->isChecked()) {
					panel->check_box(each)->click();
				}
			}
			expect(panel->checked() == core::plan_profile_data_reset(aReset).Selection, "the boxes hold the selection and what it implies");
			panel->clear_button()->click();
			QApplication::processEvents();
			qt::profile_reset_confirmation* question = nullptr;
			for (auto* dialog : QApplication::topLevelWidgets()) {
				for (auto* candidate : dialog->findChildren<QDialog*>(QStringLiteral("profileResetConfirmation"))) {
					if (auto* typed = dynamic_cast<qt::profile_reset_confirmation*>(candidate); typed && typed->isVisible() && core::plan_profile_data_reset(typed->reset()).Selection == core::plan_profile_data_reset(aReset).Selection) {
						question = typed;
					}
				}
				if (auto* typed = dynamic_cast<qt::profile_reset_confirmation*>(dialog); typed && typed->isVisible() && core::plan_profile_data_reset(typed->reset()).Selection == core::plan_profile_data_reset(aReset).Selection) {
					question = typed;
				}
			}
			expect(question != nullptr, "the row asks its confirmation");
			if (question->copy_box() != nullptr) {
				question->copy_box()->setChecked(false);
			}
			if (question->acknowledge_box() != nullptr) {
				question->acknowledge_box()->setChecked(true);
			}
			question->confirm_button()->click();
			auto said = QString{ };
			try {
				until([&] {
					auto* const now      = runtime();
					auto* const reopened = window();
					said                 = reopened != nullptr ? reopened->statusBar()->currentMessage() : QString{ };
					// An allocator may reuse the destroyed runtime's address. Its
					// retired QObject and public window authority identify lifetimes.
					return retiredWindow.isNull() && now != nullptr && !now->windows().empty() && now->windows().front() != beforeContext
						&& reopened != nullptr && said.startsWith(aNotice);
				},
					  "the profile reopens on a new runtime and says what was reset", 60000);
			} catch (...) {
				std::cerr << "PROFILE_RESET_NOTICE:expected=" << aNotice.toStdString() << ":said=" << said.toStdString() << '\n';
				throw;
			}
			std::cout << "PROFILE_RESET_LIFETIME:retired-window;fresh-context;runtime-address-reused="
					  << (reinterpret_cast<std::uintptr_t>(runtime()) == beforeAddress) << '\n';
		}
	};
}

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QApplication application{ aArgc, aArgv };
	QApplication::setQuitOnLastWindowClosed(false);
	QTemporaryDir temporary{ qEnvironmentVariable("QUALIFICATION_TARGET_ROOT", QDir::tempPath()) + QStringLiteral("/profile-reset-XXXXXX") };
	expect(temporary.isValid(), "disposable app root exists");
	const auto root = e2e::private_data_root(temporary).value_or(fs::path{ });
	expect(!root.empty(), "private application root");

	app::detail::github_public_path_fixture_options options;
	options.ApplicationDataRoot    = root;
	options.RegisteredDeviceCourse = true;
	options.IndependentWindowReads = true;
	options.RepeatReadSessions     = true;
#if defined(_WIN32) && !defined(NDEBUG)
	// Use the existing reopen allowance for Windows Debug's first window.
	constexpr auto initialWindowWaitMs = 60000;
#else
	constexpr auto initialWindowWaitMs = 30000;
#endif
	auto   startup      = std::optional<app::profile_desktop_startup_result>{ };
	auto   startupClock = QElapsedTimer{ };
	course run{ .Root = root };
	startupClock.start();
	std::cerr << "PROFILE_RESET_STARTUP:begin\n";
	run.Desktop = app::detail::github_application_fixture_access::start_desktop(
		app::detail::github_public_path_fixture::profile_window_restoration_v1, options,
		[&](app::profile_desktop_startup_result aResult) { startup = std::move(aResult); });
	const auto startReturnedMs = startupClock.elapsed();
	const auto refused         = [&] { return startup && !*startup; };
	try {
		until([&] { return refused() || run.window() != nullptr; }, "real profile desktop starts", initialWindowWaitMs);
		expect(!refused() && run.window() != nullptr, "real profile desktop starts");
	} catch (...) {
		const auto source = app::startup_failure_source();
		std::cerr << "PROFILE_RESET_STARTUP:failed completion=";
		if (refused()) {
			std::cerr << "refused failure_code=" << static_cast<int>(startup->error());
		} else {
			std::cerr << (startup ? "accepted" : "pending");
		}
		std::cerr << " refusal=" << app::profile_startup_refusal_name() << " source=" << source.substr(0U, source.find(": "))
				  << " start_return_ms=" << startReturnedMs << " elapsed_ms=" << startupClock.elapsed() << " wait_limit_ms=" << initialWindowWaitMs << '\n';
		throw;
	}
	std::cout << "PROFILE_RESET_STARTUP:window start_return_ms=" << startReturnedMs << " elapsed_ms=" << startupClock.elapsed() << " wait_limit_ms=" << initialWindowWaitMs << '\n';
	run.window()->show();
	until([&] { return fs::exists(root / "state/v1/review-queue.sqlite3"); }, "the profile made its stores");
	// [[BPR-2308]] retired the Review Cycles store, the one review store a
	// profile made at start; the review stores are checked where they exist,
	// below.
	const auto missingStores = [&] {
		auto missing = std::string{ };
		for (const auto* name : { "appearance-settings", "epoch-catalog" }) {
			if (!fs::exists(root / "state/v1" / (std::string{ name } + ".sqlite3"))) {
				missing += std::string{ " " } + name;
			}
		}
		return missing;
	};
	try {
		until([&] { return missingStores().empty(); }, "the profile made a store of each kind");
	} catch (...) {
		std::cerr << "missing stores:" << missingStores() << '\n';
		throw;
	}

	// An unacknowledged destructive reset never reaches the desktop.
	{
		auto* const before = run.runtime();
		auto* const shown  = run.window();
		shown->open_settings(qt::settings_page::storage_and_privacy);
		auto* const question = shown->profile_reset_panel_widget()->ask(reset::everything);
		question->confirm_button()->click();
		for (auto round = 0; round < 50; ++round) {
			QApplication::processEvents();
			QThread::msleep(2);
		}
		expect(run.runtime() == before && question->isVisible(), "an unacknowledged Reset everything does nothing");
		question->reject();
		// Asking for everything checked every box; a person unchecks them.
		shown->profile_reset_panel_widget()->select_all_box()->click();
	}

	const auto logs = log_files(root);
	expect(!logs.empty(), "the profile has diagnostic logs");
	const auto checkKeptLogs = [&] {
		for (const auto& path : logs) {
			expect(fs::exists(root / path), "no reset removes a diagnostic log");
		}
	};

	// Reset settings: its stores go; review data, caches, saved sources and sign-in stay the same files.
	{
		const auto settings = identities(root, settings_stores());
		const auto other    = identities(root, [] { auto all = review_stores(); all.merge(cache_stores()); all.merge(kept_stores()); return all; }());
#if !defined(_WIN32)
		const auto held = hold_removed_stores(root, settings);
#endif
		run.reset_from_settings(reset::settings, QStringLiteral("Cleared: Settings, Agent setup."));
		for (const auto& [store, before] : settings) {
#if !defined(_WIN32)
			expect(!before || held.at(store).unlinked(), "Reset settings unlinks the retained original store");
#endif
			expect(!before || identity(root / "state/v1" / (store + ".sqlite3")) != before, "Reset settings removed each settings store");
		}
		for (const auto& [store, before] : other) {
			expect(!before || identity(root / "state/v1" / (store + ".sqlite3")) == before, "Reset settings keeps every other store as the same file");
		}
		checkKeptLogs();
	}
	// Clear caches: the comparison history goes; review data and settings stay.
	{
		const auto caches = identities(root, cache_stores());
		const auto other  = identities(root, [] { auto all = review_stores(); all.merge(kept_stores()); return all; }());
#if !defined(_WIN32)
		const auto held = hold_removed_stores(root, caches);
#endif
		run.reset_from_settings(reset::caches, QStringLiteral("Caches cleared"));
		for (const auto& [store, before] : caches) {
#if !defined(_WIN32)
			expect(!before || held.at(store).unlinked(), "Clear caches unlinks the retained original store");
#endif
			expect(!before || identity(root / "state/v1" / (store + ".sqlite3")) != before, "Clear caches removed each cache store");
		}
		for (const auto& [store, before] : other) {
			expect(!before || identity(root / "state/v1" / (store + ".sqlite3")) == before, "Clear caches keeps review data and saved sources");
		}
		checkKeptLogs();
	}
	// Reset review data: the review stores go; saved sources and sign-in stay.
	{
		static_cast<void>(review_store(root));
		const auto review = identities(root, review_stores());
		const auto kept   = identities(root, kept_stores());
		expect(std::ranges::any_of(review, [](const auto& aStore) { return aStore.second.has_value(); }), "a review store exists before its reset");
#if !defined(_WIN32)
		const auto held = hold_removed_stores(root, review);
#endif
		run.reset_from_settings(reset::review_data, QStringLiteral("Cleared: Review data."));
		for (const auto& [store, before] : review) {
#if !defined(_WIN32)
			expect(!before || held.at(store).unlinked(), "Reset review data unlinks the retained original store");
#endif
			expect(!before || identity(root / "state/v1" / (store + ".sqlite3")) != before, "Reset review data removed each review store");
		}
		for (const auto& [store, before] : kept) {
			expect(!before || identity(root / "state/v1" / (store + ".sqlite3")) == before, "Reset review data keeps saved sources and sign-in");
		}
		checkKeptLogs();
	}
	// [[BPR-2377]]. Agent sessions and workspaces alone: BetterPullReview's
	// conversations go from the agent setup store, which stays the same file
	// with its agent setup; nothing else changes.
	{
		const auto agentStore = root / "state/v1/agent-setup.sqlite3";
		auto       binding    = core::agent_revision_binding{ };
		binding.Host          = core::git_host_id{ 1 };
		binding.Repository    = core::repository_id{ 2 };
		binding.PullRequest   = core::pull_request_id{ 3 };
		binding.BaseOid       = *core::parse_git_commit_oid(std::string(40U, '1'));
		binding.HeadOid       = *core::parse_git_commit_oid(std::string(40U, '2'));
		const auto scope      = std::string{ "course:agent-a:agent-tab" };
		{
			auto       natives = adapters::sqlite::make_native_agent_session_store(root);
			const auto made    = natives->choose(scope, "claude", binding, "");
			expect(made && natives->append(made->Id, { "A question kept by the course", "An answer", "Answered" }) && natives->rename(scope, made->Id, "Course session"),
				   "a named agent session is kept before the clear");
		}
		const auto agentIdentity = identity(agentStore);
		const auto other         = identities(root, [] { auto all = review_stores(); all.merge(cache_stores()); all.merge(kept_stores()); return all; }());
		run.reset_from_settings(reset::agent_sessions, QStringLiteral("Cleared: Agent sessions, Agent workspaces."));
		// [[BPR-2541]]. The profile the clear restarted opens its stores
		// meanwhile; this course's own read of the file waits its turn.
		auto history = adapters::sqlite::make_native_agent_session_store(root)->history(scope, "claude");
		bpr::tests::wait_for_state([&] {
			history = adapters::sqlite::make_native_agent_session_store(root)->history(scope, "claude");
			return history.has_value();
		},
								   "the agent sessions can be read after the clear");
		expect(history && history->Entries.empty() && history->Turns.empty(),
			   "the agent session and its transcript are gone: "
				   + (history ? std::to_string(history->Entries.size()) + " sessions, " + std::to_string(history->Turns.size()) + " turns"
							  : "the history read failed (" + std::to_string(static_cast<int>(history.error())) + ")"));
		expect(agentIdentity && identity(agentStore) == agentIdentity, "the agent setup store stays the same file");
		for (const auto& [store, before] : other) {
			expect(!before || identity(root / "state/v1" / (store + ".sqlite3")) == before, "clearing agent sessions keeps every other store as the same file");
		}
		checkKeptLogs();
	}
	// Two categories at once, under one confirmation: caches and review data go
	// together, the rest stays.
	{
		static_cast<void>(review_store(root));
		const auto removed = identities(root, [] { auto all = review_stores(); all.merge(cache_stores()); return all; }());
		const auto kept    = identities(root, [] { auto all = settings_stores(); all.merge(kept_stores()); return all; }());
#if !defined(_WIN32)
		// [[BPR-2099]]. Reopening can recreate a selected store immediately.
		const auto held = hold_removed_stores(root, removed);
#endif
		run.reset_from_settings(core::profile_data_reset_selection{ reset::caches }.with(reset::review_data), QStringLiteral("Cleared: Caches, Review data."));
		for (const auto& [store, before] : removed) {
#if !defined(_WIN32)
			expect(!before || held.at(store).unlinked(), "the combined reset unlinks each retained selected store");
#endif
			expect(!before || identity(root / "state/v1" / (store + ".sqlite3")) != before, "the two checked categories were both removed");
		}
		for (const auto& [store, before] : kept) {
			expect(!before || identity(root / "state/v1" / (store + ".sqlite3")) == before, "the unchecked ones stay the same files");
		}
		checkKeptLogs();
	}

	run.Desktop->quit();
	until([&] { return run.Desktop->is_quiescent(); }, "desktop drains");
	run.Desktop.reset();

	// A damaged comparison history stops the profile at start; the same
	// profile opens once a cache reset runs before its stores.
	{
		const auto catalog = root / "state/v1/epoch-catalog.sqlite3";
		expect(fs::exists(catalog), "the catalog was made again after the cache reset");
		for (const auto* sidecar : { "-wal", "-shm" }) {
			std::error_code ignored;
			fs::remove(root / "state/v1" / (std::string{ "epoch-catalog.sqlite3" } + sidecar), ignored);
		}
		{
			std::fstream      damaged{ catalog, std::ios::in | std::ios::out | std::ios::binary };
			const std::string garbage(4096, 'Z');
			damaged.write(garbage.data(), static_cast<std::streamsize>(garbage.size()));
		}
		const auto reviewStore = review_store(root);
		const auto ledger      = reviewStore.empty() ? std::optional<tests::sqlite_contract::file_identity>{ } : identity(reviewStore);
		auto       failed      = false;
		run.Desktop            = app::detail::github_application_fixture_access::start_desktop(app::detail::github_public_path_fixture::profile_window_restoration_v1, options, [&](auto aResult) { failed = !aResult; });
		until([&] { return failed && run.Desktop->is_quiescent(); }, "a damaged comparison history stops the profile at start");
		run.Desktop.reset();
		auto recovered      = options;
		recovered.DataReset = core::profile_data_reset_request{ reset::caches };
		run.Desktop         = app::detail::github_application_fixture_access::start_desktop(app::detail::github_public_path_fixture::profile_window_restoration_v1, recovered, [](auto) { });
		until([&] { return run.window() != nullptr && run.window()->statusBar()->currentMessage().startsWith(QStringLiteral("Caches cleared")); }, "the profile opens after a cache reset run before its stores", 60000);
		expect(ledger.has_value() && identity(reviewStore) == ledger, "recovery keeps the review data");
		run.Desktop->quit();
		until([&] { return run.Desktop->is_quiescent(); }, "desktop drains after recovery");
		run.Desktop.reset();
	}
	expect(e2e::remove_course_root(temporary), "course root removed");
	std::cout << "profile-data-reset-public-path:pass settings caches review-data agent-sessions caches+review-data unacknowledged-refused logs-kept sign-in-stores-kept startup-recovery\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
