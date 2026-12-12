---
schema: "implement-rfc.card.v1"
id: "BPR-2610"
title: "Keep local commits on the draft branch"
status: "Done"
rfcs: ["RFC-BPR-0114"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A1"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"78de04a0c56a778a53ccb882353c0075311ce525","evidence":{"kind":"command","detail":"macOS dev CTest passed core_local_changes and local_changes. Real Git refused a branch switch during consent, an amend after refreshing the other branch, and a new commit on the same branch while consent waited. The approved branch remained intact."}}]
---

# Keep local commits on the draft branch

Review A1 at `75e0879dd`.

**Reproduced with the real Git adapter.** Open the draft on `fix/ports` with a staged file, switch the worktree to a new branch named `another` outside the app, refresh Local Changes and commit. The projection showed the draft on `fix/ports` and status on `another`. The new commit was on `another`. The tip of `fix/ports` still had the old subject, `Limits`.

## Acceptance

- **AC01** Reject a changed branch or head before commit, including a checkout switch while consent is pending.
