---
schema: "implement-rfc.card.v1"
id: "BPR-2070"
title: "History runs: merge target in, squash and rebase"
status: "Parked"
rfcs: ["RFC-BPR-0115"]
metadata: {"criteria":["AC07","AC08","AC09","AC10","AC12"],"milestone_plan":{"id":"local-draft-authoring-v1","path":"docs/rfcs/plans/local-draft-authoring-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2062--BPR-2071--3110069c9cbb.json","imported_from":"docs/rfcs/assets/local-draft-authoring-v1/cards/DRAFT-0009-history-runs-merge-squash-rebase.md"}
depends_on: ["BPR-2068", "BPR-2066"]
parked_on: "human-review"
---

# History runs: merge target in, squash and rebase

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0115](../../rfcs/RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md), criteria `AC07`, `AC08`, `AC09`, `AC10`, `AC12`.

The three history runs, their preconditions and their further allowance; the record of the earlier head; the mechanical reports (complete or not, identical content after a squash, files changed on both sides after a merge or rebase, anything else that moved); and the stop before rewriting commits observed on the hosted branch.

## Intended verification

Fixture agents that perform each operation on real temporary repositories, including a merge left in progress, a squash that changes content and a rebase of pushed commits followed by a refused Push. The owner's look (AC12) is an attended review on a frozen build with the fixture agent.

## Verification on 2026-12-13

Revision `f30d1dd73e7ca581119a90faf09ba445bd2830d0`.

- AC07 and AC08. The local draft rechecks the branch, head, clean state,
  target and consent before launch. A rewrite requests its separate
  allowance. The owner can decline rewriting a hosted or tracked commit.
  A changed branch, edited file or moved head invalidates the earlier choice.
- AC09 and AC10. The mechanical result records the previous head. A merge
  left in progress stays incomplete even with a resolved index. The tests
  distinguish identical and changed squash content and show shared changes
  on a merge or rebase. A divergent Push after a rewrite is refused.
  The active draft keeps the reviewed candidate until Refresh. That refresh
  preserves the candidate on an identical squash and advances it on new
  material. The pending comparison is held in the open draft.
- Both core-only draft courses and all 16 checks in the integration pass
  passed. The three desktop paths used temporary local repositories and
  the Fixture agent. They also passed at 125% font stretch, seed 2070
  and time scale 3. The freeze checked each launcher.

## Owner review

The history portion of AC12 was reviewed in session `a3af6cced97feec9b072fc86d88adccf` at
`/Users/jaeger/.attended-review-state/bpr-history-20261213.L4GXhz1A/history/state` with three candidates at event 9,
one for each report. The frozen executable SHA-256 is
`f6238138ff1da5ccdd68d0d7d2ffccf094759f77fde561ff361ca32a689a4770`.

## Returned decisions on 2026-12-13

Session `a3af6cced97feec9b072fc86d88adccf` returned through event 16.
The reviewed revision was `f30d1dd73e7ca581119a90faf09ba445bd2830d0`.

- Accepted `history-merge-target` (`225f9353-cce1-4c41-bd1d-fe588909c2b2`).
- Accepted `history-rebase` (`a20e0509-f712-41c3-9fc1-bbd9d192c278`).
- Accepted `history-squash` (`197b8597-3685-4e43-9444-e4aa098b6727`).

All three decisions matched the candidate fingerprints. The session released its resources at event 17. The host stopped and the frozen build was removed. The grant question and Keep and Revert still need their own decisions under AC12.

## Permission and file decisions on 2026-12-13

The three accepted history reports above stand. The remaining AC12
examples are the Edits this worktree grant and the per-file Keep and
Revert controls. The first example starts before permission. Declining
started no run. In the second, the Fixture agent created two files.
Keeping one and reverting the other left only the kept file on disk.
Both cases passed as part of eight focused checks and again through
the frozen launchers. The launcher contract also passed.

Session `4f9c318613c016ed7ac088b997b238b6` is ready and protected at event 6.
State directory `/Users/jaeger/.attended-review-state/bpr-grant-20261213.1wjLI09z/grant/state`.
Frozen revision `d37e72cd2df8fd452f5088285c25196fd06a5a70`. The two sessions on this build
use separate programs. Keep the build until both reviews end.
