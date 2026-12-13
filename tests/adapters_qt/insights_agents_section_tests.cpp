/// \file
/// \brief RFC-BPR-0121 ([[BPR-2084]]). Insights' Agents section: one row per
/// agent feature (AC05), runs and endings, spend with Not reported, and
/// suggestions for the features that offer them. When
/// `BPR_INSIGHTS_AGENTS_RENDER` names a PNG file the seeded section is
/// rendered there offscreen.
#include "../support/test_expectation.hpp"
#include "bpr/qt/insights_window.hpp"

#include <QApplication>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QStackedWidget>
#include <QTabBar>
#include <QTableWidget>

#include <cstdlib>
#include <iostream>
#include <string>

namespace {
	using namespace bpr;
	using metric  = core::insights_agent_metric;
	using feature = core::insights_agent_feature;

	void set(core::insights_agent_counts& aCounts, const metric aMetric, const std::uint64_t aValue) { aCounts[static_cast<std::size_t>(aMetric)] = aValue; }
	auto counts(std::array<core::insights_agent_counts, core::insights_agent_feature_count>& aRange, const feature aFeature) -> core::insights_agent_counts&
	{
		return aRange[static_cast<std::size_t>(aFeature)];
	}
	auto cell(const QTableWidget& aTable, const feature aFeature, const int aColumn) -> QString
	{
		const auto* item = aTable.item(static_cast<int>(aFeature), aColumn);
		return item != nullptr ? item->text() : QString{ };
	}

	/// The fixture's seeded counts: a session of AI review with one run that
	/// reported no cost, Enhance and Tours with suggestions, an Agent tab
	/// that never reported a cost, and a feature never used.
	auto seeded() -> application::insights_snapshot
	{
		auto snapshot              = application::insights_snapshot{ };
		snapshot.BuiltUnixSeconds  = 1'790'000'000;
		snapshot.Agents.Available  = true;
		snapshot.Agents.Today      = 20'720;
		snapshot.Agents.StartedDay = 20'700;
		auto& month                = snapshot.Agents.Ranges[1];
		auto& review               = counts(month, feature::ai_review);
		set(review, metric::started, 6);
		set(review, metric::answered, 4);
		set(review, metric::failed, 1);
		set(review, metric::stopped, 1);
		set(review, metric::spend, 2'480'000'000U);
		set(review, metric::reported, 5);
		set(review, metric::unreported, 1);
		set(review, metric::offered, 23);
		set(review, metric::kept, 9);
		set(review, metric::dismissed, 8);
		auto& enhance = counts(month, feature::enhance);
		set(enhance, metric::started, 12);
		set(enhance, metric::answered, 12);
		set(enhance, metric::spend, 140'000'000U);
		set(enhance, metric::reported, 12);
		set(enhance, metric::offered, 11);
		set(enhance, metric::kept, 7);
		set(enhance, metric::dismissed, 3);
		auto& tour = counts(month, feature::tour);
		set(tour, metric::started, 3);
		set(tour, metric::answered, 3);
		set(tour, metric::spend, 610'000'000U);
		set(tour, metric::reported, 3);
		set(tour, metric::offered, 14);
		set(tour, metric::kept, 10);
		set(tour, metric::dismissed, 2);
		auto& chat = counts(month, feature::agent_tab);
		set(chat, metric::started, 5);
		set(chat, metric::answered, 4);
		set(chat, metric::stopped, 1);
		set(chat, metric::unreported, 5);
		snapshot.Agents.Ranges[2] = month;
		snapshot.Agents.Ranges[0] = month;
		// [[BPR-2101]]. The agents' folders on disk, one measure cut short.
		snapshot.StorageUnixSeconds = snapshot.BuiltUnixSeconds;
		snapshot.Storage            = {
			{ .Name = "insights.sqlite3", .Bytes = 2'400'000U },
			{ .Name = "Agent workspaces", .Bytes = 41'800'000'000U, .CutShort = true },
			{ .Name = "Agent scratch folders", .Bytes = 96'500'000U },
		};
		snapshot.TotalBytes = 41'898'900'000U;
		snapshot.CutShort   = true;
		return snapshot;
	}
}

auto main(int argc, char** argv) -> int
try {
	using tests::expect;
	QApplication        application{ argc, argv };
	qt::insights_window window;
	window.apply(seeded());
	auto* tabs = window.findChild<QTabBar*>(QStringLiteral("insightsTabs"));
	expect(tabs != nullptr && tabs->tabText(tabs->count() - 1) == QStringLiteral("Agents"), "Insights has an Agents section");
	tabs->setCurrentIndex(tabs->count() - 1);
	auto* table = window.findChild<QTableWidget*>(QStringLiteral("insightsAgentFeatures"));
	expect(table != nullptr, "the section has its feature table");
	expect(table->alternatingRowColors(), "alternating rows keep wide run and suggestion counts together");

	// AC05. Every agent feature core counts has its row, labelled as core names it.
	expect(table->rowCount() == static_cast<int>(core::insights_agent_feature_count), "one row per agent feature: a feature with no row fails here");
	for (std::size_t index = 0; index < core::insights_agent_feature_count; ++index) {
		const auto label = core::insights_agent_feature_label(static_cast<feature>(index));
		expect(cell(*table, static_cast<feature>(index), 0) == QString::fromUtf8(label.data(), static_cast<qsizetype>(label.size())), "each row is its feature's");
	}

	// AC01, AC02. Runs, endings and spend; Not reported is never zero.
	expect(cell(*table, feature::ai_review, 1) == QStringLiteral("6") && cell(*table, feature::ai_review, 2) == QStringLiteral("4") && cell(*table, feature::ai_review, 3) == QStringLiteral("1")
			   && cell(*table, feature::ai_review, 4) == QStringLiteral("1"),
		   "runs and how they ended");
	expect(cell(*table, feature::ai_review, 5) == QStringLiteral("$2.48 + 1 not reported"), "spend sums what was reported and names what was not");
	expect(cell(*table, feature::agent_tab, 5) == QStringLiteral("Not reported"), "a feature whose runs reported nothing is Not reported, not $0.00");
	expect(cell(*table, feature::explain_file, 5) == QStringLiteral("—") && cell(*table, feature::explain_file, 1) == QStringLiteral("0"), "a feature never used shows no spend");

	// AC03. Suggestions where a feature offers them.
	expect(cell(*table, feature::ai_review, 6) == QStringLiteral("23") && cell(*table, feature::ai_review, 7) == QStringLiteral("9") && cell(*table, feature::ai_review, 8) == QStringLiteral("8")
			   && cell(*table, feature::ai_review, 9) == QStringLiteral("6"),
		   "offered, kept, dismissed and neither for finding cards");
	expect(cell(*table, feature::tour, 9) == QStringLiteral("2") && cell(*table, feature::enhance, 9) == QStringLiteral("1"), "neither for tour proposals and Enhance");
	expect(cell(*table, feature::agent_tab, 6) == QStringLiteral("—"), "a feature that offers nothing to keep shows no suggestions");

	auto* runs = window.findChild<QLabel*>(QStringLiteral("insightsAgentTotal0"));
	auto* kept = window.findChild<QLabel*>(QStringLiteral("insightsAgentTotal2"));
	expect(runs != nullptr && runs->text() == QStringLiteral("26") && kept != nullptr && kept->text() == QStringLiteral("26"), "the totals add every feature");
	auto* note = window.findChild<QLabel*>(QStringLiteral("insightsAgentsNote"));
	expect(note != nullptr && note->text().startsWith(QStringLiteral("A record of what was kept, not of what was right.")), "the section says what it is");

	// [[BPR-2101]] item 1. Storage shows the agents' folders and says when a
	// measure was cut short.
	auto* stores = window.findChild<QTableWidget*>(QStringLiteral("insightsStores"));
	auto* status = window.findChild<QLabel*>(QStringLiteral("insightsStorageStatus"));
	expect(stores != nullptr && stores->rowCount() == 3 && stores->item(1, 0)->text() == QStringLiteral("Agent workspaces") && stores->item(2, 0)->text() == QStringLiteral("Agent scratch folders"),
		   "Storage has a row for the agent workspaces and one for the scratch folders");
	expect(stores->item(1, 1)->text().startsWith(QStringLiteral("At least ")) && stores->item(1, 1)->text().endsWith(QStringLiteral("measure cut short")), "a measure cut short says so");
	expect(!stores->item(2, 1)->text().contains(QStringLiteral("cut short")), "a whole measure does not");
	expect(status != nullptr && status->text().startsWith(QStringLiteral("On disk, at least ")), "the total says it is a floor");
	auto* breakdown = window.findChild<QWidget*>(QStringLiteral("insightsStorageBreakdown"));
	expect(breakdown && breakdown->accessibleDescription().contains(QStringLiteral("At least"))
			   && breakdown->accessibleDescription().contains(QStringLiteral("Agent workspaces · ≥"))
			   && breakdown->accessibleDescription().contains(QStringLiteral("Agent scratch folders")),
		   "the overview keeps both agent totals visible even when the table scrolls and identifies partial measurements");
	auto example       = seeded();
	example.CutShort   = false;
	example.TotalBytes = 1024;
	example.GitBytes   = 512;
	example.Storage    = {
		{ .Name = "Agent workspaces", .Bytes = 256 },
		{ .Name = "Agent scratch folders", .Bytes = 128 },
		{ .Name = "Git cache", .Bytes = 512 },
		{ .Name = "Agent workspaces", .Bytes = 512, .Repository = true }
	};
	window.apply(example);
	const auto summary = breakdown->accessibleDescription();
	expect(summary.contains(QStringLiteral("Other local data · ") + QLocale{ }.formattedDataSize(128, 2))
			   && summary.contains(QStringLiteral("Agent workspaces · ") + QLocale{ }.formattedDataSize(256, 2)),
		   "repository details cannot double count Git files or impersonate a named category");
	example.TotalBytes.reset();
	window.apply(example);
	expect(breakdown->accessibleDescription().contains(QStringLiteral("Unavailable")) && !breakdown->accessibleDescription().contains(QStringLiteral("%")), "unavailable totals have no shares");
	example.TotalBytes = 0;
	example.GitBytes   = 0;
	example.Storage.clear();
	window.apply(example);
	expect(!breakdown->accessibleDescription().contains(QStringLiteral("%")) && !breakdown->accessibleDescription().contains(QStringLiteral("Unavailable")), "a measured zero has no shares and is distinct from unavailable");
	window.apply(seeded());
	if (const QString storage = qEnvironmentVariable("BPR_INSIGHTS_STORAGE_RENDER"); !storage.isEmpty()) {
		tabs->setCurrentIndex(3);
		window.setAttribute(Qt::WA_DontShowOnScreen, true);
		window.show();
		QApplication::processEvents();
		expect(window.grab().save(storage), "the storage render is saved");
		tabs->setCurrentIndex(tabs->count() - 1);
	}

	if (const QString render = qEnvironmentVariable("BPR_INSIGHTS_AGENTS_RENDER"); !render.isEmpty()) {
		window.setAttribute(Qt::WA_DontShowOnScreen, true);
		window.show();
		QApplication::processEvents();
		expect(window.grab().save(render), "the render is saved");
	}
	std::cout << "insights-agents-section:pass\n";
	return 0;
} catch (...) {
	return bpr::tests::failing_exit();
}
