---
schema: "implement-rfc.card.v1"
id: "BPR-2625"
title: "Lock the build tree with an inherited jobserver"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"T5"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"94e40a4edf222fb48311778ff6ff6972228b437c","evidence":{"kind":"command","detail":"macOS dev CTest passed test_suite_runner_contract with an inherited FIFO, both job count forms, a fake Ninja checking the live tree lock, and recursion inside a held lock."}}]
---

# Lock the build tree with an inherited jobserver

Review T5 at `75e0879dd`.

**Reproduced with a dummy Ninja executable.** I held an exclusive lock on a temporary build directory’s `.bpr-build.lock` and invoked the wrapper with inherited jobserver flags and `-j 8`. The dummy executable started immediately with both arguments intact. No shared build files were touched by the experiment.

## Acceptance

- **AC01** An inherited jobserver alone cannot bypass the directory lock or override FIFO scheduling with a job count. Preserve same-tree recursion.
