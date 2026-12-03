---
schema: "implement-rfc.card.v1"
id: "BPR-2470"
title: "Read both sides of a selected file together on a cold CLI open"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2470--BPR-2470--1ec441a0265a.json","related_rfcs":["RFC-BPR-0015","RFC-BPR-0065","RFC-BPR-0078"]}
acceptance: [{"criterion":"AC-1","outcome":"pass","revision":"50d74db63bca","evidence":{"kind":"command","detail":"application_epoch_host and gh_cli_git_smart_transport verified one API request and seven gh launches for two selected text blobs, previously two and 14. With the actual BPR-Test #43 commits and absent blobs, 21 of 22 interleaved pairs were faster, with a median within-pair saving of 118 ms. The quieter repeat's medians were 948 ms and 822 ms."}},{"criterion":"AC-2","outcome":"pass","revision":"50d74db63bca","evidence":{"kind":"command","detail":"application_epoch_host checked the per-side grant, both byte limits, the identity of each returned blob, a mismatched retained head and refusal on authentication or cancellation. A partial reply retried only the omitted OID. gh_cli_git_smart_transport and github_provider exercised the account-checked REST fallback and revoked accounts."}},{"criterion":"AC-3","outcome":"pass","revision":"50d74db63bca","evidence":{"kind":"command","detail":"application_epoch_host checked an added file, retained bytes and the existing overlapping single-read fallback. application_first_tab_comparison, application_large_review_prepared_open, application_progressive_open_public_path and both application_file_open_while_loading public paths passed. git_sparse_cache_contract and architecture_boundaries also passed."}}]
---

# Read both sides of a selected file together on a cold CLI open

When a reviewer opened a modified file in a sparse PR and neither blob had
been prepared, the CLI sent two concurrent requests. Local Git also
inspected the same retained refs and root trees once per side.

## Acceptance

- A selected text file with two missing blobs reaches the diff through one
  bounded, viewer-checked request. Verify the request count and compare
  transport timings on the designated live repository.
- Preserve exact blob identities, authority, cancellation and byte limits.
  Read each side the text response cannot supply through the existing exact
  fallback, without requesting a successful side again.
- Preserve single-side reads, local and prepared hits, and concurrent reads
  for transports without batching. Exercise the file-open public path.

## Verification

On macOS, the production Git cache and GitHub CLI transport read
`prefetch-probe/module_00.cpp` from `MikeMarcin/BPR-Test#43`. The cache
held the actual base and head commits and trees. Both blobs were absent
from disk on every trial. Each run timed the two path lookups, cache
misses, retained-ref and commit inspections, and authenticated retrieval
of the same verified bytes. PR setup, SQLite, diff computation and
rendering sit outside these timings.

Across two runs of 11 pairs, the order alternated between the old sequence
and the new one. Retrieval improved in 21 of the 22 pairs. The median
within-pair saving was 118 ms (12%). The first run overlapped other tests
and the machine load changed midway. Its separate medians were 1833 ms
before and 2096 ms after, and its median within-pair saving was 131 ms.
After those tests finished, the medians were 948 ms before and 822 ms
after, including 264 ms and 163 ms respectively spent in local Git.

The local saving comes from inspecting the two retained refs once per
file when both commits belong to the same epoch. Each side still checks
its own catalog anchor, residency and commit. Seven interleaved trials of
the authenticated transport alone took a median 664 ms for the former
parallel reads and 712 ms for the batch. The CLI contract counted a
reduction from two API requests and 14 `gh` launches to one request and
seven launches for two small text blobs. Each credential acquisition runs
`gh --version`, checks help for `api`, `repo clone`, `auth git-credential`
and `auth token`, then runs `gh auth token --hostname … --user …`. The
seventh process runs `gh api graphql`. Sign-in is outside this count.

`application_epoch_host` opens a selected file through the diff host and
repository actor. Its one-batch assertion failed on the previous loader.
It verifies byte order, retained bytes, bounds, a missing side on either
end, an added file, a refused or cancelled request, a forged answer,
and a retained head that disagrees with the selected commit.
`gh_cli_git_smart_transport` checks that an omitted binary side takes
one exact REST read with its viewer checks and skips a repeated text
query. The Git cache and provider contracts, progressive and in-flight
file opens, first tab and prepared-file public paths also passed.
