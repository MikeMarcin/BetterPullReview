---
schema: "implement-rfc.card.v1"
id: "BPR-2477"
title: "Reuse verified commit trees when a PR file opens"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2477--BPR-2478--8aa23dcdd92d.json"}
acceptance: [{"criterion":"AC-1","outcome":"pass","revision":"b2d560476","evidence":{"kind":"command","detail":"The installed Git process contract logged exactly one batch invocation. Actual SHA-1 and SHA-256 stores rejected missing root trees and distinguished absent ancestry."}},{"criterion":"AC-2","outcome":"pass","revision":"b2d560476","evidence":{"kind":"command","detail":"application_epoch_host observed one retained pair and zero separate commit inspections for both cold file and three-file preparation. The missing-endpoint, changed-head and revocation cases passed."}},{"criterion":"AC-3","outcome":"pass","revision":"b2d560476","evidence":{"kind":"command","detail":"Seventeen paired local reads and nine paired live reads verified the same identities. The live median fell from 769 to 645 ms, and four offscreen file-opening/public safety courses passed."}}]
---

# Reuse verified commit trees when a PR file opens

## Acceptance

- Check an exact commit, optional first parent and present root tree in one Git process, including the missing-root case.
- Use one retained-epoch inspection for both sides of a selected or prepared sparse comparison while preserving exact side, authority, residency and revocation checks.
- Measure the cold two-sided path against its previous implementation and exercise installed Git and application file-opening contracts.

## Verification

The installed Git contract checks for exactly one child process per commit
inspection. It exercises SHA-1 and SHA-256 stores, a resident parent, a root
commit, a sparse missing parent, and a physically missing root tree. A corrupt
root still fails. Extra, truncated and wrongly typed batch output is refused.

The application host verifies each selected side's catalog anchor and commit
against one retained pair. The cold open previously checked four commits at
three processes each. It now checks the base and head once at one process
each, reducing the commit/tree portion from twelve Git children to two.
Preparing a three-file window also checks the pair once, and tests for a
missing endpoint or mismatched head exercise the refusal path. Preparation
checks the identities of retained blobs without copying their content.

Two macOS Debug binaries used the same sparse pack and verified the same
two text blobs of MikeMarcin/BPR-Test PR 43 with installed Git. Alternating
which binary ran first across 17 pairs, the local path and cache checks took
204.6 ms and 88.3 ms at the median. With the authenticated GitHub fetch, the
nine before/after medians were 769 and 645 ms. The median of the paired
savings was 131 ms and all nine opens improved. These measurements start at
path lookup and end at verified bytes, before rendering.

The installed Git process and cache contracts, application epoch host, and
offscreen selected-file safety, progressive PR open, open-while-loading and
open-while-loading failure courses passed.
