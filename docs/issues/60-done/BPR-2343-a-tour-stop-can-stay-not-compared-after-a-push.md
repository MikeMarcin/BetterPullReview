---
schema: "implement-rfc.card.v1"
id: "BPR-2343"
title: "After a push a tour stop can stay \"not compared yet\" with nothing to ask again"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2343--BPR-2343--b12b541dcd31.json","origin":"BPR-2215 known 0.5.0 intermittent, waived by the owner's standing rule (2026-11-21)","related_cards":["BPR-2215"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"f1da03f48","evidence":{"kind":"observation","detail":"With the check forced to find nothing readable (local edit, reverted), the push course fails at 'every stop is compared with the pushed head' and prints tour-material trace lines naming both pushed-head publications and every skipped check"}},{"criterion":"AC2","outcome":"pass","revision":"f1da03f48","evidence":{"kind":"observation","detail":"Gap closed on main by 808827d43 (recheck at the material queue drain; the course waits for the pushed-head publication) and ed5e79de9 (recheck on publication), confirmed against the trace of passing runs. Local load did not reproduce the original miss (negative control passed 70 of 70)"}},{"criterion":"AC3","outcome":"pass","revision":"f1da03f48","evidence":{"kind":"command","detail":"30 of 30 serial under 16 CPU spinners on 97b237f7b; 30 of 30 as 3x10 parallel copies with 16 spinners at f1da03f48","command":"ctest --preset dev -R ^application_review_tour_publication_push$"}}]
---

# BPR-2343: After a push a tour stop can stay "not compared yet" with nothing to ask again

## Finding

`application_review_tour_publication_push` fails intermittently on macOS at
"every stop is compared with the pushed head" (the wait at line 261): both
stops stay `unchecked`. 2 of 15 at `ed5e79de9`, once alone at 22.7 s; it
passes on Windows and Ubuntu.

`check_tour_material` runs when the tour's presentation changes and skips a
stop whose code the epoch cannot yet realign to the new head ("asked again"
on a later presentation). When the head's diff is published after the last
presentation, nothing asks again. `ed5e79de9` makes the window ask again
whenever a selected diff is published; that narrows the gap but does not close
it.

## Next step

Log each tour-material check (stop, head, outcome) and each diff publication
(file, head), so a miss shows which publication the stops never saw, then
close the gap.

## Acceptance

- AC1. The log shows, on a miss, the checks and publications after the push.
- AC2. Every stop is compared once the pushed head's diff is available,
  whatever order presentation and publication arrive in.
- AC3. The course passes 30 of 30 on macOS under suite load.

## Validity check (2026-11-29, main `97b237f7b`)

This was a product defect, and main already fixed it before this card was
picked up. `808827d43` (cherry-picked from `923ce2e88`, 2026-11-22, "Recheck
tour material after a pushed-head read drains (BPR-2343)") left the card in
Backlog. It changed two things:

- Product: `read_next_tour_material` calls `check_tour_material` when its
  queue drains. A pushed-head publication that arrives while a material read
  is in flight (the check then returns "not now, reading") is asked again. So
  is a read that fails or leaves code uncompared, within the ledger's three
  attempts. Before, only a later presentation or publication asked again,
  and none came after the course's last `show`.
- Course: `show` waits for the stop's file to be published and displayed at
  the pushed head (`c8a86ccf`). It used to accept the old head's diff of the
  same file, so the last publication could land after the course had stopped
  causing any.

With `ed5e79de9` (the check runs on every selected-diff publication), these
triggers cover the orders the window can see after a push:

- A presentation before the epoch accepts the head ("epoch none") asks
  nothing, and the pushed-head publications that follow ask.
- A publication during a read is asked again when the queue drains.
- A failed or uncompared read is asked again at the drain.

### Reproduction on main

The local load did not reproduce the original miss. A negative control with
`808827d43`'s product line and course wait removed passed 30 of 30 at 10
parallel copies, and 40 of 40 at 20 parallel copies with 16 CPU spinners. The
pass rates on main below cannot tell the fixed build from the old one. The
evidence for AC2 is the trace below and the triggers listed above.

## Change

- Testing builds keep a bounded trace (256 lines, repeats counted) of:
  - each tour-material check: file, accepted commit..head, and its outcome
    (asked, not readable yet, not asked) or why the check did not run;
  - each material read's answer;
  - each selected-diff publication: file and head.

  The accessor is `github_application_fixture_access::tour_material_trace`.
  When "every stop is compared with the pushed head" expires, the push course
  prints the trace on stderr as `tour-material:` lines. All of it is inside
  `BPR_BUILD_TESTING`.
- `application_review_round_trip_composition_contract`: production app
  digest resealed, with a note (`f0fea73b…`).

A passing run on main reads, in order:

1. `check: head d590bd57 epoch none`
2. `publication: secondary.cpp at c8a86ccf`
3. `check: review.cpp d590bd57..c8a86ccf asked`
4. `check: secondary.cpp … asked`
5. `check: not now reading` (3 times)
6. `read: review.cpp compared`
7. `publication: review.cpp at c8a86ccf`
8. `check: not now reading`
9. `read: secondary.cpp compared`

## Verification

macOS arm64, dev preset. Evidence revision `f1da03f48`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | Course with the check forced to find nothing readable (local edit `if (true \|\| !context)`, reverted). It fails at "every stop is compared with the pushed head". The trace on stderr names `publication: secondary.cpp at c8a86ccf` and `publication: review.cpp at c8a86ccf`, and every check after the push reads `… d590bd57..c8a86ccf not readable yet` | pass |
| AC2 | `808827d43`'s drain recheck and `ed5e79de9`'s publication recheck, read against the trace of passing runs: a publication during a read is asked again at the drain, and the pushed-head publications ask after checks that ran before the epoch accepted the head. Local load did not reproduce the miss, so there is no failing run to compare before and after the fix | pass |
| AC3 | `application_review_tour_publication_push` on main `97b237f7b`: 30 of 30 serial under 16 CPU spinners. At `f1da03f48`: 30 of 30, run as 3 batches of 10 parallel copies with 16 CPU spinners while the application target built | pass |
| Focused | `ctest --preset dev -R "^application_review_round_trip_composition_contract$\|^application_review_tour_publication_"`: 14 of 14 passed. `format_check.py` and `tidy.py --warnings-as-errors` (clang-format and clang-tidy 22) on the touched files: passed | pass |

Left open: if the draft's revision moves during a Preview repair,
`read_next_tour_repair` returns without clearing `TourRepairRequests`.
`check_tour_material` refuses while that queue is non-empty, so a push during
a Preview repair could leave stops "not compared yet" until the next Preview.
No course exercises this, it is not this course's order, and this card does
not change it.
