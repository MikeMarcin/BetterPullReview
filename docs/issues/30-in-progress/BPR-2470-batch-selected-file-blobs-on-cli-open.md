---
schema: "implement-rfc.card.v1"
id: "BPR-2470"
title: "Read both sides of a selected file together on a cold CLI open"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2470--BPR-2470--1ec441a0265a.json","related_rfcs":["RFC-BPR-0015","RFC-BPR-0065","RFC-BPR-0078"]}
---

# Read both sides of a selected file together on a cold CLI open

When a reviewer opens a modified file in a sparse PR and neither blob has
been prepared, the CLI currently sends a separate exact read for each side.

## Acceptance

- A selected text file with two missing blobs reaches the diff through one
  bounded, viewer-checked request. Verify the request count and compare
  transport timings on the designated live repository.
- Preserve exact blob identities, authority, cancellation and byte limits.
  Read each side the text response cannot supply through the existing exact
  fallback, without requesting a successful side again.
- Preserve single-side reads, local and prepared hits, and concurrent reads
  for transports without batching. Exercise the file-open public path.
