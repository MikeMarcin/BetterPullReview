---
schema: "implement-rfc.card.v1"
id: "BPR-2479"
title: "Launch profile core: catalogues, Standards, renderer and the argument checks on the rendering"
status: "In Progress"
rfcs: ["RFC-BPR-0134"]
depends_on: []
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2479--BPR-2488--a04f75b82e4e.json", "milestone_plan": {"id": "launch-profile-v1", "path": "docs/rfcs/plans/launch-profile-v1/milestone-plan.json"}, "milestone": "launch-rendering", "origin": "RFC-BPR-0134 proposed card DRAFT-0001, filed 2026-12-02", "stage": "1", "criteria": ["AC01", "AC15", "AC16"]}
---

# BPR-2479: Launch profile core: catalogues, Standards, renderer and the argument checks on the rendering

Part of [RFC-BPR-0134](../../rfcs/RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) (proposed as DRAFT-0001, stage 1); milestone `launch-rendering` of the [plan](../../rfcs/plans/launch-profile-v1/MILESTONES.md).

## Scope

Core: the per-protocol catalogues (Claude stream JSON, Codex JSONL, Codex App Server, Antigravity ACP), `launch_profile` stored as differences from a built-in Standard, `launch_intent`, `render_launch_arguments` returning each argument with the part it came from, the built-in Standards and their revisions, the web search expectation in the argument checks, `inspect_antigravity_arguments` and `antigravity_launch_standing`. Equivalence lists captured from the build before this RFC prove every Standard reproduces today's launches argument for argument, for every kind of run and every Web search value (the `--setting-sources user` placement differs between restricted runs and checkout chat runs: the catalogue is split so both keep their order). BPR-2467's `--add-dir=PATH`/`--plugin-dir=PATH` spelling is the Standard.

## Acceptance

- **AC01:** With no profile changed, every kind of Claude, Codex and Antigravity launch, under every Web search value its protocol offers, writes the same arguments in the same order as the build before this RFC, shown by lists captured from that build.
- **AC15:** No profile, edited or imported, makes a launch whose web access is wider than the entry's Web search setting and the kind of run allow: for an effective Off the rendered list denies search and fetch (Claude) or carries both overrides (Codex) with nothing later undoing them, for Search only it denies fetch, and an argument of the reviewer's that allows a web tool is refused at save. A profile that only moves or respells the web rules is accepted.
- **AC16:** An Antigravity launch is started only when its rendered arguments say what the admitted record says: `acp`, the host's settings folder once, each of the record's options once with its value, and nothing that contradicts them, in any order and spelling the catalogue allows. A profile that drops, repeats or contradicts one cannot be saved. The Launch Options tab, the review's scope line and the launch report say whether the launch is the qualified one or is not qualified as written. (This card owns the core check and standing; the surfaces that show the standing belong to BPR-2483 and BPR-2488.)
