---
schema: "implement-rfc.card.v1"
id: "BPR-2534"
title: "The agent host stays busy until shutdown when workspace cleanup fails"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: []
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
---

# BPR-2534: The agent host stays busy until shutdown when workspace cleanup fails

## Finding

When an agent workspace's cleanup fails
(`agent.workspace.failed … workspace_cleanup failure=cleanup_failed`), the
agent host stays busy until shutdown, which is its only cleanup retry. No
later agent work runs in that session.

Seen once in 120 runs under load on macOS, in
`application_enhance_comment_note_public_path`, during the 0.5.5 build 151
qualification round (2026-12-07).

## Acceptance

- A failed workspace cleanup releases the host for new work (the workspace is
  set aside for a later retry, not held), and the failure stays diagnosable.
- A fixture that fails one cleanup shows the next agent request running and
  the retry at a later point or at shutdown.
- No regression in the enhance-note course.
