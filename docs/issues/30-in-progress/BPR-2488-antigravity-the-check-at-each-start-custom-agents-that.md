---
schema: "implement-rfc.card.v1"
id: "BPR-2488"
title: "Antigravity: the check at each start, custom agents that speak its ACP, and the standing shown"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: ["BPR-2480", "BPR-2483"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "antigravity-start-check", "origin": "RFC-BPR-0134 proposed card DRAFT-0010, filed 2026-12-02", "stage": "2", "criteria": ["AC16", "AC18", "AC19"]}
---

# BPR-2488: Antigravity: the check at each start, custom agents that speak its ACP, and the standing shown

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0010, stage 2); milestone `antigravity-start-check` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

The host reads Antigravity's start log in BetterPullReview's own settings folder after `session/new` and before the first prompt and passes booleans only to `core::admit_antigravity_start`; the fixture writes the start log and gains the fall-back quirks; Add agent's **Speaks** offers Antigravity (ACP); the standing (qualified / not qualified as written) on Launch Options, the review's scope line and the launch report.

## Prerequisites (measurements, not owner questions)

The RFC leaves two measurements to this card; establish both before building the check at start, against a real Antigravity CLI 1.5.20 run by the qualification course (never from an implementer milestone that may not run a real agent):

1. **When the start log is complete.** That Antigravity 1.5.20, on macOS and on Linux, has written every line the check reads by the time `session/new` answers. If a line comes later, the check moves to the earliest point at which all are written, and RFC-BPR-0134 is amended first if that point is after a prompt.
2. **Which other spellings Antigravity accepts.** The catalogue starts with the record's own spellings (BPR-2479) and gains another only from a course run with it. Until then a profile can reorder Antigravity's parts and add its own arguments, and has no spelling to choose.

## Acceptance

- **AC16:** An Antigravity launch is started only when its rendered arguments say what the admitted record says: `acp`, the host's settings folder once, each of the record's options once with its value, and nothing that contradicts them, in any order and spelling the catalogue allows. A profile that drops, repeats or contradicts one cannot be saved. The Launch Options tab, the review's scope line and the launch report say whether the launch is the qualified one or is not qualified as written. (Surfaces here; the core check and standing are BPR-2479's.)
- **AC18:** Every Antigravity start, qualified or not, is checked before the first prompt is sent. A fixture that logs a fall back to the default folder, settings that did not load, the default agent, or `auto` mode is refused with that fact named and nothing sent, and the reader passes on booleans only.
- **AC19:** A custom agent can be added that speaks Antigravity's ACP. It starts on Standard (Antigravity ACP), is shown as not qualified as written, and is held to AC16, AC18 and the version admission that Antigravity CLI added as itself has.
