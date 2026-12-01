---
schema: "implement-rfc.card.v1"
id: "BPR-2441"
title: "Verify the actual launch folder across agent transports"
status: "Done"
rfcs: []
depends_on: ["BPR-2440"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2441--BPR-2442--627788396461.json","related_rfcs":["RFC-BPR-0092","RFC-BPR-0096","RFC-BPR-0104"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"283fd64f86b6b51e7708a41aa81be86534b64c4a","evidence":{"kind":"command","detail":"application_returning_review_addressed_public_path first reproduced the stale PR workspace expectation when the fixture reported its real bpr-writing folder. It passed after the launcher rebound the expectation to the writing folder. application_ask_addressed_public_path and application_fixture_agent_every_ask also passed."}},{"criterion":"AC2","outcome":"pass","revision":"283fd64f86b6b51e7708a41aa81be86534b64c4a","evidence":{"kind":"command","detail":"qt_agent_launch_canary and qt_custom_agent_check exercised the real fixture process argv for fresh exec, exact native resume and Setup Check. Stock JSONL succeeded with its folder unverified. Setup refused a reported wrong directory and qt_agent_codex_launcher_turn showed the missing report in turn activity."}},{"criterion":"AC3","outcome":"pass","revision":"283fd64f86b6b51e7708a41aa81be86534b64c4a","evidence":{"kind":"command","detail":"application_agent_launch and application_agent_protocol_loop exercised valid, missing, invalid and mismatched working-directory evidence, the authoritative App Server response and thread notification ordering. application_native_agent_sessions exercised all six composed continuation courses. The integrated 27-case CTest pass included architecture_boundaries, and clang-format 22 and clang-tidy 22 passed the changed C++ paths."}}]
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
