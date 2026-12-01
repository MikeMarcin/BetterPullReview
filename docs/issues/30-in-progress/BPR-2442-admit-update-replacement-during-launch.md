---
schema: "implement-rfc.card.v1"
id: "BPR-2442"
title: "Admit the exact macOS update replacement while LaunchServices returns"
status: "In Progress"
rfcs: []
depends_on: ["BPR-2435"]
priority: "P1"
platforms: ["mac"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2441--BPR-2442--627788396461.json","related_rfcs":["RFC-BPR-0035"]}
---

# BPR-2442: Admit the exact macOS update replacement while LaunchServices returns

A follow-up to [[BPR-2435]]. The replacement can start before the updater's
`open` process returns. Startup admission must accept its exact durable journal
identity throughout the launch and continue to refuse unrelated starts.

## Acceptance

- AC1. A transaction fixture joins and writes the matching startup receipt
  while the launch effect is active. Ordinary and foreign starts remain
  refused, and another helper cannot take transaction ownership.
- AC2. An unsuccessful launch retains the existing recovery path, and a
  matching receipt still controls successful cleanup.
