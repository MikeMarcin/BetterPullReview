---
schema: "implement-rfc.card.v1"
id: "BPR-2472"
title: "Qualify the installed GitHub CLI once per connection"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2472--BPR-2472--2c129b3b7470.json","related_rfcs":["RFC-BPR-0015","RFC-BPR-0078"]}
---

# Qualify the installed GitHub CLI once per connection

Checking the same executable's version and four help topics with each
named credential acquisition costs five local processes per operation.

## Acceptance

- A connection qualifies its installed executable once. Its reads,
  concurrent operations and Git object transport reuse those results.
- A changed executable requires a fresh successful qualification. Failed
  or cancelled probes remain retryable. The named credential is still
  retrieved and checked for each operation.
- Verify actual process counts for sign-in and an uncached two-sided
  file read, plus the established cancellation and account checks.
