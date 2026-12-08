#include "../support/test_expectation.hpp"
#include "bpr/adapters/sqlite/insights_storage.hpp"
#include "bpr/application/insights_observer.hpp"
#include "scratch_root.hpp"

#include <sqlite3.h>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <string>

// RFC-BPR-0121 ([[BPR-2084]]). The Agents section's counts in the private
// Insights store: counted once at the event, never decreasing, started with
// the first launch that counts them, reset with the store, exported as counts
// and sums only.
namespace {
	using namespace bpr;
	using metric = core::insights_agent_metric;

	void execute(const std::filesystem::path& aFile, const std::string& aSql)
	{
		sqlite3* database = nullptr;
		tests::expect(sqlite3_open_v2(aFile.string().c_str(), &database, SQLITE_OPEN_READWRITE, nullptr) == SQLITE_OK, "the store opens directly");
		const auto status = sqlite3_exec(database, aSql.c_str(), nullptr, nullptr, nullptr);
		sqlite3_close(database);
		tests::expect(status == SQLITE_OK, "the direct statement runs");
	}
	auto open(const std::filesystem::path& aRoot) -> std::unique_ptr<application::insights_storage_port>
	{
		return adapters::sqlite::make_insights_storage(aRoot, [] { return std::vector<application::insights_storage_row>{ }; });
	}
	auto all_time(const core::insights_agents_snapshot& aSnapshot, const core::insights_agent_feature aFeature, const metric aMetric) -> std::uint64_t
	{
		return aSnapshot.Ranges[2][static_cast<std::size_t>(aFeature)][static_cast<std::size_t>(aMetric)];
	}
	auto event(const core::insights_agent_event_kind aKind, const core::insights_agent_feature aFeature, std::string aIdentity = { }) -> core::insights_agent_event
	{
		const auto now = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		return { .Kind = aKind, .Feature = aFeature, .Identity = std::move(aIdentity), .UnixSeconds = now, .LocalDay = application::local_insights_day(now) };
	}
}

auto main() -> int
try {
	using tests::expect;
	using kind    = core::insights_agent_event_kind;
	using feature = core::insights_agent_feature;
	namespace fs  = std::filesystem;
	tests::sqlite_contract::scratch_root scratch{ "insights-agents" };
	const auto                           file = scratch.path() / "state/v1/insights.sqlite3";
	const auto                           now  = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	const auto                           day  = application::local_insights_day(now);

	expect(adapters::sqlite::insights_agents_export_section(scratch.path()).empty(), "an export cannot initialize the store");

	// AC04. A store made before this build has review stats and no agent
	// counts: its upgrade starts counting agents now, not when reviews started.
	auto store = open(scratch.path());
	store.reset();
	execute(file, "DROP TABLE insights_agent_days; DROP TABLE insights_agent_suggestions; DROP TABLE insights_agent_metadata; PRAGMA user_version=5; UPDATE insights_metadata SET started_unix_seconds=1000000000");
	store         = open(scratch.path());
	auto snapshot = store->agents(now);
	expect(snapshot.Available && snapshot.StartedDay == day && snapshot.StartedDay != application::local_insights_day(1000000000), "agent counts start with the first launch of a build that has them");
	expect(all_time(snapshot, feature::agent_tab, metric::started) == 0, "nothing is backfilled");

	// AC01, AC02. One session's runs and endings; reported costs sum and a
	// missing cost is Not reported.
	auto runs = std::vector<core::insights_agent_event>{ };
	for (int index = 0; index < 3; ++index) {
		runs.push_back(event(kind::started, feature::ai_review));
	}
	auto answered     = event(kind::ended, feature::ai_review);
	answered.Cost     = core::agent_cost{ 412'356'700U };
	auto unreported   = event(kind::ended, feature::ai_review);
	unreported.Ending = core::insights_agent_ending::failed;
	auto stopped      = event(kind::ended, feature::ai_review);
	stopped.Ending    = core::insights_agent_ending::stopped;
	stopped.Cost      = core::agent_cost{ 7'000'000U };
	runs.insert(runs.end(), { answered, unreported, stopped });
	store->record_agents(runs);
	snapshot = store->agents(now);
	expect(all_time(snapshot, feature::ai_review, metric::started) == 3 && all_time(snapshot, feature::ai_review, metric::answered) == 1 && all_time(snapshot, feature::ai_review, metric::failed) == 1
			   && all_time(snapshot, feature::ai_review, metric::stopped) == 1,
		   "runs and how each ended are stored as they happened");
	expect(all_time(snapshot, feature::ai_review, metric::spend) == 419'356'700U && all_time(snapshot, feature::ai_review, metric::unreported) == 1, "spend sums the reported costs; the run with none adds nothing");
	expect(snapshot.Ranges[0] == snapshot.Ranges[2] && snapshot.Ranges[1] == snapshot.Ranges[2], "today's counts are in every range");

	// AC03. Offered, kept, dismissed: each once, never decreasing; keeping
	// then removing (here: dismissing, or keeping again) subtracts nothing.
	store->record_agents({ event(kind::offered, feature::ai_review, "CARD_CANARY/0"), event(kind::offered, feature::ai_review, "CARD_CANARY/1"), event(kind::offered, feature::ai_review, "CARD_CANARY/2"),
						   event(kind::offered, feature::ai_review, "CARD_CANARY/0") });
	store->record_agents({ event(kind::kept, feature::ai_review, "CARD_CANARY/0"), event(kind::dismissed, feature::ai_review, "CARD_CANARY/0"), event(kind::kept, feature::ai_review, "CARD_CANARY/0"),
						   event(kind::dismissed, feature::ai_review, "CARD_CANARY/1"), event(kind::kept, feature::ai_review, "NEVER_OFFERED") });
	store->record_agents({ event(kind::offered, feature::enhance, "ENHANCE_CANARY/1"), event(kind::kept, feature::enhance, "ENHANCE_CANARY/1"), event(kind::offered, feature::tour, "TOUR_CANARY/1") });
	store.reset();
	store    = open(scratch.path());
	snapshot = store->agents(now);
	expect(all_time(snapshot, feature::ai_review, metric::offered) == 3 && all_time(snapshot, feature::ai_review, metric::kept) == 1 && all_time(snapshot, feature::ai_review, metric::dismissed) == 1,
		   "each card is offered once and decided once; a decision on one never offered is not counted");
	expect(core::insights_agent_neither(snapshot.Ranges[2][static_cast<std::size_t>(feature::ai_review)]) == 1, "the undecided card is neither");
	expect(all_time(snapshot, feature::enhance, metric::kept) == 1 && all_time(snapshot, feature::tour, metric::offered) == 1, "Enhance and tour proposals are counted in their own rows");
	store->record_agents({ event(kind::kept, feature::ai_review, "CARD_CANARY/0"), event(kind::offered, feature::ai_review, "CARD_CANARY/1") });
	expect(store->agents(now) == snapshot, "identities persist across a restart: nothing counts twice");

	// AC04. The anonymized export holds counts and sums only.
	const auto exported = adapters::sqlite::insights_agents_export_section(scratch.path());
	expect(exported.starts_with("{\"section\":\"insights_agents\",\"features\":{\"agent_tab\":") && exported.ends_with("}}\n"), "the export is one Agents section");
	expect(exported.find("\"ai_review\":{\"started\":3,\"answered\":1,\"failed\":1,\"stopped\":1,\"spend_nanodollars\":419356700,\"reported\":2,\"not_reported\":1,\"offered\":3,\"kept\":1,\"dismissed\":1}") != std::string::npos,
		   "the export carries the all-time counts and sums");
	for (const auto canary : { "CANARY", "NEVER_OFFERED", "state/v1" }) {
		expect(exported.find(canary) == std::string::npos, "the export carries no identity or path");
	}

	// AC04. Reset and purge remove the store with the review stats; the next
	// launch starts counting again from nothing.
	store.reset();
	for (const auto* suffix : { "", "-wal", "-shm" }) {
		fs::remove(file.string() + suffix);
	}
	store    = open(scratch.path());
	snapshot = store->agents(now);
	expect(snapshot.Available && all_time(snapshot, feature::ai_review, metric::started) == 0 && all_time(snapshot, feature::ai_review, metric::offered) == 0, "a reset store starts its agent counts again");

	// [[BPR-2101]] item 1. The agents' workspaces and scratch folders are
	// measured with the stores, by a walk that never follows a link and says
	// when it was cut short.
	{
		const auto workspaces = scratch.path() / "agent-workspaces";
		const auto outside    = scratch.path() / "outside";
		fs::create_directories(workspaces / "one" / "deep");
		fs::create_directories(outside);
		const auto write = [](const fs::path& aFile, const std::size_t aBytes) {
			std::ofstream{ aFile, std::ios::binary } << std::string(aBytes, 'x');
		};
		write(workspaces / "one" / "a", 1000U);
		write(workspaces / "one" / "deep" / "b", 24U);
		write(outside / "big", 50000U);
		// Windows may refuse an unprivileged link; the sum is the same then.
		std::error_code linked;
		fs::create_directory_symlink(outside, workspaces / "link", linked);
		const auto whole = adapters::sqlite::measure_insights_folder("Agent workspaces", workspaces);
		expect(whole.Bytes == std::optional<std::uint64_t>{ 1024U } && !whole.CutShort, "a folder's files are summed and a link into another tree counts nothing");
		const auto cut = adapters::sqlite::measure_insights_folder("Agent workspaces", workspaces, 2U);
		expect(cut.Bytes.has_value() && *cut.Bytes <= 1024U && cut.CutShort, "a walk past its bound reports what it counted as cut short");
		const auto missing = adapters::sqlite::measure_insights_folder("Agent scratch folders", scratch.path() / "none");
		expect(missing.Bytes == std::optional<std::uint64_t>{ 0U } && !missing.CutShort, "a folder not yet made holds nothing");
		store.reset();
		store = adapters::sqlite::make_insights_storage(
			scratch.path(), [] { return std::vector<application::insights_storage_row>{ }; },
			{ { .Name = "Agent workspaces", .Path = workspaces }, { .Name = "Agent scratch folders", .Path = scratch.path() / "none" } });
		const auto measured = store->measure();
		const auto row      = std::ranges::find(measured.Storage, std::string{ "Agent workspaces" }, &application::insights_storage_row::Name);
		expect(row != measured.Storage.end() && row->Bytes == std::optional<std::uint64_t>{ 1024U }, "Insights' storage rows include the agent workspaces");
		expect(std::ranges::find(measured.Storage, std::string{ "Agent scratch folders" }, &application::insights_storage_row::Name) != measured.Storage.end(), "and the scratch folders");
		expect(measured.TotalBytes.has_value() && *measured.TotalBytes >= 1024U && !measured.CutShort, "the total counts them");
	}

	std::cout << "insights-agents-storage:pass\n";
	return 0;
} catch (...) {
	return bpr::tests::failing_exit();
}
