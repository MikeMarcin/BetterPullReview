---
schema: "implement-rfc.card.v1"
id: "BPR-2441"
title: "Verify the actual launch folder across agent transports"
status: "In Progress"
rfcs: []
depends_on: ["BPR-2440"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2441--BPR-2442--627788396461.json","related_rfcs":["RFC-BPR-0092","RFC-BPR-0096","RFC-BPR-0104"]}
---

# BPR-2441: Verify the actual launch folder across agent transports

A follow-up to [[BPR-2440]]. The launcher must verify the folder it actually
uses for fresh tool-free writing. Codex JSONL needs an explicit exec working
folder, and setup must distinguish missing working-directory evidence from
confirmation. Claude and Codex App Server must require the evidence on the
startup frame that establishes the session when a folder is expected.

## Acceptance

- AC1. Tool-free returned-review drafting succeeds when its Claude fixture
  reports the actual empty writing folder.
- AC2. Codex JSONL fresh, resumed and Setup Check processes receive the
  authoritative working folder at the exec level. A reported mismatch refuses
  the run, and stock JSONL frames without a directory remain usable with the
  limitation disclosed.
- AC3. Missing, empty or invalid Claude and Codex App Server startup directory
  reports cannot falsely confirm a workspace. App Server startup and supported
  continuations preserve protocol ordering and exact session binding.
