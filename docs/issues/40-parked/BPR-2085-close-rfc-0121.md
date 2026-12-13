---
schema: "implement-rfc.card.v1"
id: "BPR-2085"
title: "Verify and close RFC-BPR-0121"
status: "Parked"
rfcs: ["RFC-BPR-0121"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06"],"milestone_plan":{"id":"agent-assistance-v1","path":"docs/rfcs/plans/agent-assistance-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2073--BPR-2085--88e53295c309.json","imported_from":"docs/rfcs/assets/agent-assistance-v1/cards/DRAFT-0013-close-agent-insights.md","draft_title":"Close the Agents section in Insights"}
depends_on: ["BPR-2084"]
closeout_for: ["RFC-BPR-0121"]
parked_on: "human-review"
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

The macOS Insights, invocation and storage courses passed again. A real agent session with a reported cost is still needed to compare its Agent tab total with the corresponding sum in Insights.

The installed-agent exercise can spend provider usage. The guide uses
a separate live profile at `06ef6b826` and disposable test data. Its
launcher passed the self-test and offscreen startup check. No installed
agent was asked. The guide is active as `3a2fd1a6-47fb-4ec7-ac06-ce8224b35a03`
at `/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/installed/state`. Enter no credentials in the guide.
