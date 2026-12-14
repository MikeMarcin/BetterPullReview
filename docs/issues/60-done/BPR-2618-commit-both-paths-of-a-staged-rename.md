---
schema: "implement-rfc.card.v1"
id: "BPR-2618"
title: "Commit both paths of a staged rename"
status: "Done"
rfcs: ["RFC-BPR-0124"]
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A9"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"78de04a0c56a778a53ccb882353c0075311ce525","evidence":{"kind":"command","detail":"macOS dev CTest passed core_local_changes and local_changes. The real Git fixture inspects the named commit tree and staged index after git mv. The old path disappears and an unrelated staged file stays staged. Partial and recreated-source selections are refused."}}]
---

# Commit both paths of a staged rename

Review A9 at `75e0879dd`.

**Reproduced with the real Git adapter and the host’s named-file commit path.** Stage `src/strict.cpp` → `src/safer.cpp` with `git mv`, refresh, then commit all paths returned by `uncommitted_paths` using `Only`. The new commit contained both files. The index still held `D src/strict.cpp`. The normal commit of the whole index is a separate path.

## Acceptance

- **AC01** A named-file commit records the rename atomically and preserves unrelated staged work.
