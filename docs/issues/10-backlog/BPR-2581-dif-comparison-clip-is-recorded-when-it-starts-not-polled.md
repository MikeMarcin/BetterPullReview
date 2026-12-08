---
schema: "implement-rfc.card.v1"
id: "BPR-2581"
title: "Dif comparison clip is recorded when it starts, not polled"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows","mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json", "origin": "full Windows suites on 2026-12-08, recorded on BPR-2525"}
---

# BPR-2581: Dif comparison clip is recorded when it starts, not polled

## Finding

`application_agent_finding_dif_context_contract` failed `dif-showed-comparison` in one Windows suite: `agent_finding_composition_public_path.cpp:689` polls the frame for the one-shot `compare_glance` clip (about 1 s), so a loaded run can miss it (evidence `0:1:1:1:1:1:0`).

## Acceptance

- The course records the clip when the Dif starts it, and passes under `--profile hostile` and in two full Windows suites.
