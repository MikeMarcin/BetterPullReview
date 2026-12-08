#include "../support/test_expectation.hpp"
#include "bpr/core/insights_agents.hpp"

#include <iostream>
#include <set>
#include <string>

// RFC-BPR-0121 ([[BPR-2084]]). The Agents section's counting, decided in core.
int main()
{
	using namespace bpr;
	using core::insights_agent_event_kind;
	using core::insights_agent_feature;
	using tests::expect;
	using metric  = core::insights_agent_metric;
	const auto at = [](const core::insights_agent_counts& aCounts, const metric aMetric) { return aCounts[static_cast<std::size_t>(aMetric)]; };

	// AC05. Every feature has a stable export name and a row label, each
	// distinct; a launch path or entry point without a row fails the build.
	auto names  = std::set<std::string>{ };
	auto labels = std::set<std::string>{ };
	for (std::size_t index = 0; index < core::insights_agent_feature_count; ++index) {
		const auto feature = static_cast<insights_agent_feature>(index);
		names.emplace(core::insights_agent_feature_name(feature));
		labels.emplace(core::insights_agent_feature_label(feature));
		expect(core::insights_agent_feature_name(feature) != "unknown" && core::insights_agent_feature_label(feature) != "Unknown", "every agent feature names its row");
	}
	expect(names.size() == core::insights_agent_feature_count && labels.size() == core::insights_agent_feature_count, "each feature has its own row");
	auto rows = std::set<insights_agent_feature>{ };
	for (std::size_t path = 0; path < core::agent_run_path_count; ++path) {
		for (std::size_t entry = 0; entry < core::agent_entry_point_count; ++entry) {
			for (std::size_t operation = 0; operation < core::workshop_operation_count; ++operation) {
				const auto feature = core::insights_agent_feature_of(static_cast<core::agent_run_path>(path), static_cast<core::agent_entry_point>(entry), static_cast<core::workshop_operation>(operation));
				expect(feature.has_value() == (static_cast<core::agent_run_path>(path) != core::agent_run_path::agent_check), "every run path but setup's agent check counts in a row");
				if (feature) {
					rows.insert(*feature);
				}
			}
		}
		if (const auto feature = core::insights_agent_feature_of(static_cast<core::agent_run_path>(path), std::nullopt, std::nullopt)) {
			rows.insert(*feature);
		}
	}
	expect(rows.size() == core::insights_agent_feature_count, "every row is reachable from some run");
	expect(core::insights_agent_feature_of(core::agent_run_path::agent_tab, core::agent_entry_point::run_ai_review, std::nullopt) == insights_agent_feature::ai_review, "Run AI review counts in its own row");
	expect(core::insights_agent_feature_of(core::agent_run_path::assistance_first_answer, core::agent_entry_point::workshop_comment, core::workshop_operation::suggest_change) == insights_agent_feature::suggested_change, "Suggest the change counts apart from Enhance");
	expect(core::insights_agent_feature_of(core::agent_run_path::agent_tab, core::agent_entry_point::workshop_comment, core::workshop_operation::shorten) == insights_agent_feature::enhance, "a prose workshop operation is Enhance");
	expect(core::insights_agent_feature_of(core::agent_run_path::assistance_first_answer, std::nullopt, std::nullopt) == insights_agent_feature::local_check, "a first answer with no action is a local draft's check");
	expect(core::insights_agent_feature_of(core::agent_run_path::tour_enhance, core::agent_entry_point::ask_about_selection, std::nullopt) == insights_agent_feature::enhance, "a tour field's Enhance is Enhance");

	// AC01, AC02. Runs and endings; spend sums what was reported, and a run
	// with no reported cost is Not reported and adds nothing.
	auto       total = core::insights_agent_counts{ };
	const auto add   = [&total](const core::insights_agent_event& aEvent) {
		const auto delta = core::insights_agent_delta(aEvent);
		for (std::size_t index = 0; index < total.size(); ++index) {
			total[index] += delta[index];
		}
	};
	for (int run = 0; run < 4; ++run) {
		add({ .Kind = insights_agent_event_kind::started });
	}
	add({ .Kind = insights_agent_event_kind::ended, .Ending = core::insights_agent_ending::answered, .Cost = core::agent_cost{ 410'000'000U } });
	add({ .Kind = insights_agent_event_kind::ended, .Ending = core::insights_agent_ending::answered, .Cost = core::agent_cost{ 90'000'000U } });
	add({ .Kind = insights_agent_event_kind::ended, .Ending = core::insights_agent_ending::failed });
	add({ .Kind = insights_agent_event_kind::ended, .Ending = core::insights_agent_ending::stopped, .Cost = core::agent_cost{ 0U } });
	expect(at(total, metric::started) == 4 && at(total, metric::answered) == 2 && at(total, metric::failed) == 1 && at(total, metric::stopped) == 1, "each run's start and ending is counted once");
	expect(at(total, metric::spend) == 500'000'000U, "spend is the sum the agents reported");
	expect(at(total, metric::reported) == 3 && at(total, metric::unreported) == 1, "a reported zero is a figure; a missing cost is Not reported");

	// AC03. Offered, kept, dismissed and neither, each once and never down.
	const auto offer = core::insights_agent_event{ .Kind = insights_agent_event_kind::offered, .Feature = insights_agent_feature::ai_review, .Identity = "card/1" };
	auto       keep  = offer;
	keep.Kind        = insights_agent_event_kind::kept;
	auto dismiss     = offer;
	dismiss.Kind     = insights_agent_event_kind::dismissed;
	expect(core::insights_agent_admitted(offer, { }), "a new suggestion is offered");
	expect(!core::insights_agent_admitted(offer, { .Offered = true }), "a suggestion offered again is not counted twice");
	expect(core::insights_agent_admitted(keep, { .Offered = true }), "a kept offered suggestion is counted");
	expect(!core::insights_agent_admitted(keep, { .Offered = true, .Decided = true }) && !core::insights_agent_admitted(dismiss, { .Offered = true, .Decided = true }), "a second decision, removing a kept item among them, changes nothing");
	expect(!core::insights_agent_admitted(keep, { }), "a decision on a suggestion offered before counting began is not counted");
	auto unnamed     = offer;
	unnamed.Identity = { };
	expect(!core::insights_agent_admitted(unnamed, { }), "a suggestion with no identity is not counted");
	auto suggestions                                         = core::insights_agent_counts{ };
	suggestions[static_cast<std::size_t>(metric::offered)]   = 5;
	suggestions[static_cast<std::size_t>(metric::kept)]      = 2;
	suggestions[static_cast<std::size_t>(metric::dismissed)] = 1;
	expect(core::insights_agent_neither(suggestions) == 2, "neither is offered less those decided");

	// Finding cards: drafted or kept as a local comment is kept; reopened is nothing.
	const auto digest = core::digest_agent_findings("[]");
	const auto cards  = core::insights_finding_cards_offered(digest, 3, "s");
	expect(cards.size() == 3 && cards[2].Identity != cards[1].Identity && cards[0].Feature == insights_agent_feature::ai_review, "each card of a block is offered under its own identity");
	const auto drafted = core::insights_finding_card_event({ .Findings = digest, .Ordinal = 2, .State = core::agent_finding_card_disposition::drafted }, "s");
	expect(drafted && drafted->Kind == insights_agent_event_kind::kept && drafted->Identity == cards[2].Identity, "a drafted card is kept under the identity it was offered by");
	const auto noted = core::insights_finding_card_event({ .Findings = digest, .Ordinal = 0, .State = core::agent_finding_card_disposition::noted }, "s");
	expect(noted && noted->Kind == insights_agent_event_kind::kept, "a card kept as a local comment is kept");
	const auto dismissed = core::insights_finding_card_event({ .Findings = digest, .Ordinal = 1, .State = core::agent_finding_card_disposition::dismissed }, "s");
	expect(dismissed && dismissed->Kind == insights_agent_event_kind::dismissed, "a dismissed card is dismissed");
	expect(!core::insights_finding_card_event({ .Findings = digest, .State = core::agent_finding_card_disposition::open }, "s"), "a reopened card subtracts nothing");

	// Tour proposals: offered on arrival, kept or dismissed on decision, superseded neither.
	auto session = core::tour_agent_session{ };
	session.Runs.push_back({ .Id = core::tour_agent_run_id{ 1 }, .Request = core::tour_agent_request::draft_tour });
	session.Runs.push_back({ .Id = core::tour_agent_run_id{ 2 }, .Request = core::tour_agent_request::rewrite });
	auto proposal = core::tour_proposal{ .Run = core::tour_agent_run_id{ 1 } };
	for (std::uint32_t ordinal = 1; ordinal <= 3; ++ordinal) {
		proposal.Items.push_back({ .Text = "stop", .Run = core::tour_agent_run_id{ 1 }, .Ordinal = ordinal });
	}
	proposal.Items.push_back({ .Text = "rewrite", .Run = core::tour_agent_run_id{ 2 }, .Ordinal = 4 });
	auto offered = core::insights_tour_proposal_events(session, std::nullopt, proposal, "t");
	expect(offered.size() == 4 && offered[0].Kind == insights_agent_event_kind::offered && offered[0].Feature == insights_agent_feature::tour && offered[3].Feature == insights_agent_feature::enhance,
		   "each new part is offered, an Enhance run's under Enhance");
	auto decided              = proposal;
	decided.Items[0].Decision = core::tour_proposal_decision::accepted;
	decided.Items[1].Decision = core::tour_proposal_decision::discarded;
	const auto outcomes       = core::insights_tour_proposal_events(session, proposal, decided, "t");
	expect(outcomes.size() == 2 && outcomes[0].Kind == insights_agent_event_kind::kept && outcomes[0].Identity == offered[0].Identity && outcomes[1].Kind == insights_agent_event_kind::dismissed,
		   "an accepted part is kept and a discarded one dismissed, under their offered identities");
	expect(core::insights_tour_proposal_events(session, decided, decided, "t").empty(), "an unchanged proposal counts nothing again");
	expect(core::insights_tour_proposal_events(session, decided, std::nullopt, "t").empty(), "a superseded proposal is neither");

	// AC04 ranges: this week, 30 days, all time; future days are not counted.
	const auto today                               = std::int64_t{ 20000 }; // a Monday is ((day + 3) % 7 == 0)
	const auto monday                              = today - ((today + 3) % 7 + 7) % 7;
	auto       buckets                             = std::vector<core::insights_agent_bucket>{ };
	auto       one                                 = core::insights_agent_counts{ };
	one[static_cast<std::size_t>(metric::started)] = 1;
	buckets.push_back({ .Day = today, .Feature = insights_agent_feature::tour, .Counts = one });
	buckets.push_back({ .Day = monday - 1, .Feature = insights_agent_feature::tour, .Counts = one });
	buckets.push_back({ .Day = today - 40, .Feature = insights_agent_feature::tour, .Counts = one });
	buckets.push_back({ .Day = today + 1, .Feature = insights_agent_feature::tour, .Counts = one });
	const auto snapshot = core::build_insights_agents(buckets, today - 50, today);
	const auto tour     = static_cast<std::size_t>(insights_agent_feature::tour);
	expect(snapshot.Available && snapshot.StartedDay == today - 50, "the snapshot says when counting started");
	expect(at(snapshot.Ranges[0][tour], metric::started) == 1 && at(snapshot.Ranges[1][tour], metric::started) == 2 && at(snapshot.Ranges[2][tour], metric::started) == 3,
		   "this week, 30 days and all time follow the Reviews ranges");

	// AC04 export: counts and sums only, by stable name.
	auto allTime                                                         = std::array<core::insights_agent_counts, core::insights_agent_feature_count>{ };
	allTime[static_cast<std::size_t>(insights_agent_feature::ai_review)] = total;
	const auto exported                                                  = core::insights_agents_export(allTime);
	expect(exported.starts_with("{\"agent_tab\":{\"started\":0,") && exported.find("\"ai_review\":{\"started\":4,\"answered\":2,\"failed\":1,\"stopped\":1,\"spend_nanodollars\":500000000,\"reported\":3,\"not_reported\":1,") != std::string::npos,
		   "the export carries counts and sums per feature");
	expect(exported.find("card/") == std::string::npos && exported.find('/') == std::string::npos, "the export carries no identity");
	std::cout << "insights-agents-core:pass\n";
}
