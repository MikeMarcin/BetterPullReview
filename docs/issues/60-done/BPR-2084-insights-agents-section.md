---
schema: "implement-rfc.card.v1"
id: "BPR-2084"
title: "The Agents section in Insights"
status: "Done"
rfcs: ["RFC-BPR-0121"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0012-insights-agents-section.md"}
depends_on: []
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"command","detail":"application_agent_invocation_host and application_insights_public_path, including four AI review runs, three answered and one failed."}},{"criterion":"AC02","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"command","detail":"The Qt and public-path tests distinguish $2.25 reported with one missing from zero. The SQLite course verifies the stored sum."}},{"criterion":"AC03","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"command","detail":"core_insights_agents and sqlite_insights_agents_storage cover offered and decided once, including prior keeps across restart."}},{"criterion":"AC04","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"command","detail":"sqlite_insights_agents_storage covers the earlier store version, purge, reset and anonymized counters without the text canaries."}},{"criterion":"AC05","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"command","detail":"qt_insights_agents_section compares every feature label and row to the core catalog. The composed render holds all ten features."}},{"criterion":"AC06","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"observation","detail":"The owner accepted agents-counts in decision 055afb18-e03c-486c-a469-8f0a3c60b511. Both themes were checked separately after adding the requested alternating rows."}}]
---

# The Agents section in Insights

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0121](../../rfcs/RFC-BPR-0121-insights-shows-what-the-agents-did-and-what-was-kept.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`.

The closed list of agent features in core; counting runs, endings, reported spend and suggestion outcomes at the event; the store, purge, reset and export rules of RFC-BPR-0086; and the Agents section. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core and store tests in the shape of the existing review-stat ones, including a missing cost and a kept-then-removed item. A test that fails when an agent feature has no row. The owner's look (AC06) is an attended review on a frozen build with seeded counts.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/agent-assistance-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Not built: insights_window.cpp has no Agents section.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Progress 2026-12-07 (stopped at the owner's request)

Built on lane `worktree-agent-aa24593555a72eedf` (commit "Count agent runs and
kept suggestions for Insights' Agents section"). `frontend-design:frontend-design`
was loaded before the Qt work.

- Core `bpr/core/insights_agents.hpp`: the closed list of ten features, the
  run-path mapping (no `default`; an agent check counts nowhere), once-only
  suggestion admission, ranges and the export object.
- Store: `insights.sqlite3` schema 6 (agent days, suggestion identities, its
  own start time); `record_agents`/`agents`; export section `insights_agents`.
- Counting: the agent invocation host (started, ended with reported cost,
  offered finding cards), the finding-card host (kept, dismissed), Enhance
  (offered on a shown suggestion, kept on Use, dismissed on Discard), tour
  proposals (pending, accepted, discarded), the local-draft runner.
- Qt: Insights' seventh tab, Agents.

Evidence (all passed on the uncommitted-then-committed tree,
`ctest --test-dir build/dev -R '^(...)$'`):

- AC01: `application_agent_invocation_host` (new
  `test_a_run_is_counted_for_insights_where_it_ran`: one started, one ended
  answered without cost, two cards offered); `sqlite_insights_agents_storage`;
  `application_insights_public_path` (the composed app's Agents tab shows the
  fixture store's AI review runs, 4 = 3 answered + 1 failed).
- AC02: `qt_insights_agents_section` ("$2.48 + 1 not reported", "Not
  reported", never $0.00); `sqlite_insights_agents_storage` (sum of reported
  costs; the run without one adds nothing); public path "$2.25 + 1 not reported".
- AC03: `core_insights_agents`, `sqlite_insights_agents_storage` (offered
  once, decided once, across restart; keep-then-dismiss and a decision on an
  un-offered card subtract and add nothing).
- AC04: `sqlite_insights_agents_storage` (a v5 store upgrades with counting
  starting now; reset removes the store and counting starts again; the export
  holds counts and sums only, canaries absent).
- AC05: `qt_insights_agents_section` (one row per core feature) and the
  `-Wswitch` build over `insights_agent_feature_of`.
- Also passed: `core_insights`, `application_insights_host`,
  `sqlite_insights_storage`, `architecture_boundaries`, the composition
  contract's manifest digest (resealed), `verify_test_waits.py`, the
  documentation gate, clang-format 22 over every changed C++ file.

Remaining:

- AC06: freeze a tests-on build on the `insights-budget-v1` fixture (it now
  seeds three weeks of agent counts and two 3 MiB scratch folders) with
  `scripts/freeze_attended_build.py freeze --fixture insights-budget-v1
  --open-pull-request`, open Insights › Agents, and ask one Accept/Reject
  question. Not frozen: the owner asked to stop first.
- clang-tidy over the changed files was not run.
- Then park on `human-review`; BPR-2085 closes after AC06.

## Awaiting owner review 2026-12-12

AC06 has its own question, `agents-counts`.
Session `4104dc453259b804f86309c2fe118f5f` is ready for decisions.
The state directory is
`/Users/jaeger/.attended-review-state/bpr-insights-20261212.SoahsVEB/state`.
The frozen build uses `57b43de4f30d1eb48eab340ce2b7e8268604b560` and
`insights-budget-v1`. The launcher opened the sample pull request offscreen
with the fixture agent. The later change to turn admission leaves these
views unchanged. The composed Insights test measured 6 MiB in the two
scratch folders and verified the seeded counts and unreported costs.
Qt and public-path tests passed. Both private HTTPS and loopback served
the ready questions. No owner answer is assumed.

## Owner review on 2026-12-13

Session `4104dc453259b804f86309c2fe118f5f` returned through event 25.
The reviewed revision was `57b43de4f30d1eb48eab340ce2b7e8268604b560`.

- Accepted `agents-counts` (`055afb18-e03c-486c-a469-8f0a3c60b511`).

The owner asked for alternating backgrounds on the accepted table. The
new test failed on the plain table and passed with Qt's alternating row
colors. I checked both application renders. All ten feature rows fit and
both themes distinguish adjacent rows. The five checks below passed in
the Mac dev build. The separate real-session comparison belongs to [[BPR-2085]].
