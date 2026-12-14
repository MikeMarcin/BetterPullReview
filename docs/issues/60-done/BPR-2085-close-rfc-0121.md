---
schema: "implement-rfc.card.v1"
id: "BPR-2085"
title: "Verify and close RFC-BPR-0121"
status: "Done"
rfcs: ["RFC-BPR-0121"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0013-close-agent-insights.md","draft_title":"Close the Agents section in Insights"}
depends_on: ["BPR-2084"]
closeout_for: ["RFC-BPR-0121"]
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"78158946b8be416bbd696d416f2ca601b76738fa","evidence":{"kind":"command","detail":"The composed fixture passed again. In a fresh profile a single live question produced one Agent tab run and one answer in Insights. application_agent_invocation_host and application_insights_public_path, including four AI review runs, three answered and one failed."}},{"criterion":"AC02","outcome":"pass","revision":"78158946b8be416bbd696d416f2ca601b76738fa","evidence":{"kind":"command","detail":"The live session reported 1,397,280 billionths of a dollar. Both the one-run Agent tab row of Insights and the session showed less than $0.01. The mixed fixture also passed. The Qt and public-path tests distinguish $2.25 reported with one missing from zero. The SQLite course verifies the stored sum."}},{"criterion":"AC03","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"command","detail":"core_insights_agents and sqlite_insights_agents_storage cover offered and decided once, including prior keeps across restart."}},{"criterion":"AC04","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"command","detail":"sqlite_insights_agents_storage covers the earlier store version, purge, reset and anonymized counters without the text canaries."}},{"criterion":"AC05","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"command","detail":"qt_insights_agents_section compares every feature label and row to the core catalog. The composed render holds all ten features."}},{"criterion":"AC06","outcome":"pass","revision":"57b43de4f30d1eb48eab340ce2b7e8268604b560","evidence":{"kind":"observation","detail":"The owner accepted agents-counts in decision 055afb18-e03c-486c-a469-8f0a3c60b511. Both themes were checked separately after adding the requested alternating rows."}}]
---

# BPR-2085: Verify and close RFC-BPR-0121

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0121](../../rfcs/RFC-BPR-0121-insights-shows-what-the-agents-did-and-what-was-kept.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`.

Acceptance assessment for the Agents section.

## Intended verification

Judge every criterion on the composed application, and compare one real session's Agent tab cost with the section's sum.

## Closeout checklist

RFC base: `a9663a706fd72061f60b615bd8e749ee0ddb66b5`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** For a fixture session, the Agents section's runs per feature and their endings equal the runs that session started and how each ended. | The invocation host and Insights application course counted four review runs, three answered and one failed. | Pass (fixture) | `57b43de4f` |
| **AC02:** Spend per feature equals the sum of the costs the agent reported for its runs, and a run with no reported cost shows as Not reported and adds nothing to the sum. | Qt and SQLite distinguish the $2.25 sum from the separate run that reported no amount. | Pass (fixture) | `57b43de4f` |
| **AC03:** Offered, kept, dismissed and neither are counted for finding cards, Enhance and tour proposals, each once and never decreasing, and keeping then removing a kept item does not subtract. | The core and SQLite tests check a single decision per offer and retention across restart. | Pass (fixture) | `57b43de4f` |
| **AC04:** The counts start with the first run of a build that has the section, follow the review stats' purge and reset rules, and the anonymized export holds counts and sums only. | The migration, purge, reset and anonymized counters passed without retaining the sample text. | Pass (fixture) | `57b43de4f` |
| **AC05:** An agent feature with no Insights row fails a test. | The Qt course compares each label and row with the core feature catalog. The composed view covers all ten features. | Pass (fixture) | `57b43de4f` |
| **AC06:** On a frozen build with seeded counts, the owner accepts the Agents section. | The owner accepted agents-counts in decision 055afb18-e03c-486c-a469-8f0a3c60b511. Both appearances were checked after the requested alternating rows. See [[BPR-2084]]. | Owner accepted | `57b43de4f` |

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Closeout; waits on BPR-2084.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Verification on 2026-12-13

An offscreen macOS application with a fresh profile opened the disposable
MikeMarcin/BPR-Test #240 on head `09b3cabde2a6bb82a078af86c7ad3f09bf451259`.
The course used the composed application from `78158946b`, including the
uncommitted prompt import changes. A local extension of the second-account
course selected an installed Claude Code 2.1.345 entry (Haiku), verified
subscription sign-in and limited the tool-free launch to one turn.

The Agent tab session held exactly one answered turn. It reported
1,397,280 billionths of a US dollar. The session and the Agent tab
row of Insights both displayed less than $0.01. The row showed one run
and one answer. This is the provider's reported estimate for the work.
It used the subscription, with no paid API key. The composed Insights
fixture also passed with a missing cost alongside a reported amount.
The driver verified an unchanged review and removed the sample.
[[BPR-2084]] records the owner's decision.

The installed-agent guide was paused before any owner step. The direct
course supersedes its request for this card.
