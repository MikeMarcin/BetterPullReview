---
schema: "implement-rfc.card.v1"
id: "BPR-2472"
title: "Qualify the installed GitHub CLI once per connection"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2472--BPR-2472--2c129b3b7470.json","related_rfcs":["RFC-BPR-0015","RFC-BPR-0078"]}
acceptance: [{"criterion":"AC-1","outcome":"pass","revision":"a7c595c56","evidence":{"kind":"command","detail":"The gh_cli_transport concurrency test and native Git smart transport process counter verified one qualification for the pinned connection and its lanes."}},{"criterion":"AC-2","outcome":"pass","revision":"a7c595c56","evidence":{"kind":"command","detail":"Failure, cancellation, stable replacement, same-size replacement, named acquisition and account-mismatch cases passed in gh_cli_transport and gh_cli_git_smart_transport."}},{"criterion":"AC-3","outcome":"pass","revision":"a7c595c56","evidence":{"kind":"command","detail":"The native fixture counted seven children on sign-in and two on a cold two-sided file. Eighteen live BPR-Test pairs saved a median 700 ms by reusing qualification."}}]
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

## Verification

The native `gh_cli_git_smart_transport` course recorded seven child processes
for a fresh sign-in. A subsequent uncached two-sided text file took two
children for the pair, down from seven. The children were the named credential
lookup and the GraphQL read. Two separate side reads took four. A single binary
side, including the checked REST fallback, took five. A missing selected
credential stopped after its single lookup.

The `gh_cli_transport` course verified one set of five probes shared by
concurrent lanes. A cancelled waiter left its peer running. A new connection
probed again. Replacing an executable with a same-size file at the same
timestamp triggered new probes. A change during those probes prevented
credential acquisition, and the next stable attempt succeeded. Tests for
typed failures, account mismatch and cancellation passed.

On macOS, 18 alternating pairs retrieved both verified sides of
`prefetch-probe/module_00.cpp` in `MikeMarcin/BPR-Test#43` using the installed
Git and CLI. Each pair compared repeating the five probes with reusing their
connection result. Both paths read the same sparse Git cache, used one named
credential and sent one GraphQL request. Median retrieval fell from 2253 to
1556 ms. Every pair improved, with a median paired saving of 700 ms. Local
builds ran during the trials. These timings cover retrieval up to verified
blob bytes.
