---
schema: "implement-rfc.card.v1"
id: "BPR-2339"
title: "A pull request read that started before the app's own tour publication lands after it and is taken as a website edit"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2339--BPR-2342--60dd1b567452.json","origin":"BPR-2215 known 0.5.0 intermittent, waived by the owner's standing rule (2026-11-21)","related_cards":["BPR-2215"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"5f8dc8c17","evidence":{"kind":"command","detail":"core_review_tour_update covers the publication fence (none, at, after, another owner, monotonic, replacement); application_review_tour_publication_held-read failed before the fix and passes with it: observed=pushed=2de36395, verdict changed/unchecked."}},{"criterion":"AC2","outcome":"pass","revision":"5f8dc8c17","evidence":{"kind":"command","detail":"application_review_tour_publication_held-read holds a Refresh's review-thread answer across the publication and an injected push and shows neither the head revert nor the website edit; with decide_tour_read forced to current it fails again."}},{"criterion":"AC3","outcome":"pass","revision":"0ab3df682","evidence":{"kind":"command","detail":"Ubuntu 26.04 WSL2 guest (i9-10900KF), qualification-release (Release), beside five yes burners: 20 iterations of ctest -R '^application_review_tour_publication_(reconciliation|held-read)$' -j1, 20 of 20 each (reconciliation mean 9.9 s, max 18.8 s; held-read mean 10.2 s, max 22.8 s; one-minute load 2.6 to 9.1). Logs: ~/bpr-lq-a9e6/runs/bpr2339 on the station."}}]
---

# BPR-2339: A pull request read that started before the app's own tour publication lands after it and is taken as a website edit

## Finding

`application_review_tour_publication_reconciliation` fails intermittently
(4 of 20 runs on the Ubuntu guest beside five CPU burners) at "an uncompared
push leaves the stop Changed since accepted". Traced on the guest, a real
pull request read still in flight when the app publishes lands after the
course's injected push:

- the fixture server still serves the first head, so the tour's observed head
  returns to it (`accepted/none`), the fixture's late `observe_head` revert;
- or the read's comments predate the published edit, and reconciliation
  adopts the older website text as an edit (`not_accepted/text_changed`).

The course already waits for the pushed head itself (a6568dc1d) and names
what it saw on a miss (41416c318); the race remains in the product.

## Direction

Drop tour observations from reads that started before the app's own
publication: the publication's generation bounds which reads may reconcile.

## Acceptance

- AC1. A read started before a tour publication and finishing after it neither
  moves the tour's observed head back nor counts as a website edit.
- AC2. A course that holds such a read across the publication shows both.
- AC3. `application_review_tour_publication_reconciliation` passes 20 of 20
  beside the same load on the Ubuntu guest.

## Validity check (2026-11-29)

Still open on main at `51d8a7898`: no commit since 2026-11-20 touches the
tour's read generation or reconciliation (the BPR-2343 commits `808827d43`
and `f1da03f48` recheck tour material, a different gap). Reproduced
deterministically, without timing: the new course `held-read` has the
fixture answer a Refresh's review threads before the cold-profile edit and
hold that answer across the publication and an injected push, then release
it. On unchanged product code it failed at "a read that began before the
publication does not move the tour's observed head back" with
`observed=3b60c832… pushed=2de36395… body=[Website overlapping stop.]
verdict=not_accepted/text_changed`. Both symptoms of the finding showed up
in a single run.

## Fix (`5f8dc8c17`)

- Core: `core::fence_tour_publication` records the last read generation
  issued for the tour's owner when the app's own publication is received.
  It never moves the fence lower for that owner, and another owner's
  publication replaces it. `core::decide_tour_read` calls a read at or below
  the fence `stale` (`src/core/.../review_tour_reconciliation.{hpp,cpp}`).
- Host: the publication receipt sets the fence
  (`window_construction.cpp`). `compose_review_tour` asks the core first: a
  stale read changes neither `TourHead`, the observed head nor the
  reconciliation. The reread the publication already owes is newer than the
  fence and observes both. The tour is reconciled only from the snapshot its
  handoff names, never from an older snapshot the window still holds
  (`window_tours.cpp`).
- Fixture: `ThreadAnswersToHold/Held/Released` holds a read's review-thread
  answer. The injected push handoff now follows every issued read, as the
  read that saw the push would.
- Course: the shared reconciliation path waits for the publication's own
  reread before the website edits. Under load `held-read` had shown a
  Refresh absorbed by that read, which began before the edits.

## Evidence

- `core_review_tour_update`: covers the fence (no publication, at the fence,
  after it, another owner, monotonic, replacement) and shows that a stale
  observation would revert the published stop.
- `application_review_tour_publication_held-read`: failed before the fix
  (above). With `decide_tour_read` forced to `current` it fails again, and
  `core_review_tour_update` fails with it. With the fix it passes:
  `observed=2de36395… pushed=2de36395… body=[Cold-profile deliberate
  revision.] verdict=changed/unchecked`, five writes.
- Focused pass at `5f8dc8c17`, 28 of 28: `core_review_tour*`, every
  `application_review_tour_publication_*`, `application_review_tour_host`,
  `_cold_import_public_path`, `_link_public_path`, `_cli_ordinary_*`,
  `application_review_round_trip_composition_contract` (manifest resealed),
  `architecture_boundaries`, `test_network_isolation_manifest`.
- Load on macOS: `reconciliation` 20 of 20 and `held-read` 20 of 20 beside
  eight `yes` burners (`ctest --repeat until-fail:20`).
- Not run: the Ubuntu guest. AC3 asks for 20 of 20 there. The macOS run
  under load is the stand-in. The mechanism this card names is now closed by
  identity rather than timing.

## Next

AC1 and AC2 pass at `5f8dc8c17`. AC3 is still open. On the Intel Mac's
Ubuntu 26.04 Lima guest, at `5f8dc8c17` or later, run
`ctest -R '^application_review_tour_publication_(reconciliation|held-read)$' --repeat until-fail:20`
beside five CPU burners. Then finish the card to Done.

## AC3 on Ubuntu (2026-12-07, at `0ab3df682`)

The Ubuntu guest is the Windows 11 PC's Ubuntu 26.04 LTS WSL2 distro
(owner, 2026-12-07: "Windows, WSL Ubuntu, Intel Mac should all be reachable
from ssh"; the Intel Mac's Lima guest was not used). Intel i9-10900KF, 20
logical CPUs, GCC 15.2.0, `cmake --preset qualification-release` (Release,
tests on). `5f8dc8c17` is an ancestor of the tested revision.

Twenty iterations of
`ctest -R '^application_review_tour_publication_(reconciliation|held-read)$' -j1`
beside five `yes` burners the runner started and stopped by PID (one-minute
load 2.6 rising to 9.1): **20 of 20** for each course. `reconciliation` took
9.9 s on average (most 18.8 s), `held-read` 10.2 s (most 22.8 s). Per-iteration
logs and JUnit files: `~/bpr-lq-a9e6/runs/bpr2339/` on the station.
