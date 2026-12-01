---
schema: "implement-rfc.card.v1"
id: "BPR-2439"
title: "Verify and close RFC-BPR-0132"
status: "Backlog"
rfcs: ["RFC-BPR-0132"]
depends_on: ["BPR-2436","BPR-2437","BPR-2438"]
closeout_for: ["RFC-BPR-0132"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2436--BPR-2439--65b9cf51d868.json","milestone_plan":{"id":"agent-web-search-v1","path":"docs/rfcs/plans/agent-web-search-v1/milestone-plan.json"},"milestone":"web-search-ui-and-docs","origin":"imported 2026-11-30 from RFC-DRAFT-0001-agent-web-search-setting.md"}
---

# BPR-2439: Verify and close RFC-BPR-0132

Part of [RFC-BPR-0132](../../rfcs/RFC-BPR-0132-agent-web-search-setting.md); milestone `web-search-ui-and-docs` of the [plan](../../rfcs/plans/agent-web-search-v1/MILESTONES.md).

RFC base: `0c53b2089343ea62949c39b0f5e173dcc34c2363`.

## Closeout checklist

| Criterion | Result | Revision |
|---|---|---|
| **AC01:** For Claude Code and Codex, each of the offered values produces the launch described above for a conversation, observed in the launch arguments. A read-only, Enhance or one-off run has web search off under every value. | Pending | `0c53b2089` |
| **AC02:** With **Off**, a Claude Code or Codex conversation asked to search the web reports that it cannot, and no search tool call completes. With **Search only**, a search completes and appears in tool activity with its query, and a page fetch does not complete. | Pending | `0c53b2089` |
| **AC03:** Antigravity CLI offers **Off** and **Search only**, never own configuration. **Search only** launches with the search agent file only where a qualification record names it, and otherwise refuses before sending anything. Off keeps the existing records valid. | Pending | `0c53b2089` |
| **AC04:** The Agent tab's scope line and the footer tooltip name the current web search value before the first send. | Pending | `0c53b2089` |
| **AC05:** After the migration, existing Claude Code and Codex entries hold **Use the agent's own configuration**, existing Antigravity entries hold **Off**, and a newly added agent starts with **Off**. Their other settings are unchanged. Profile Settings round-trips the value, and an older importer skips only the unknown field. | Pending | `0c53b2089` |
| **AC06:** The Settings guide, the security overview and the agent boundary document describe the setting, its defaults and what each value leaves possible. | Pending | `0c53b2089` |

## Checkpoint

Initialized 2026-11-30 on import of RFC-BPR-0132 (`BPR-2436` to `BPR-2439`).
