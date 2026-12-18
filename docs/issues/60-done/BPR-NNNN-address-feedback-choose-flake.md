---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "application_address_feedback_public_path reads Choose Existing… as hidden when its step tick lands in the pass that rebuilt the worktree row"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["macos", "windows", "linux"]
metadata: {"kind":"defect","found_by":"0.6.0 release build 176, macOS Release qualification; 1 of 6 macOS Debug runs on 2026-12-17","related_cards":["BPR-2632","BPR-2105","BPR-2661"],"related_rfcs":["RFC-BPR-0122"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"A diagnostic build that runs the look's press in the same tick as its stage 0 prints ATTENDED_ADDRESS_FEEDBACK_ASKED ... choose=0 in five of six cases (the reported failure); with the fix and the press and the read forced into one tick, all six cases wait one pass and pass with choose=1."}},{"criterion":"AC2","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"address_feedback_public_path.py passes ten of ten runs beside eight CPU-bound processes on the macOS dev preset, and once through ctest."}},{"criterion":"AC3","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"coding-format-check (clang-format 22.1.8), application_composition_source_contract, application_review_round_trip_composition_contract (resealed manifest b6352d97...) and test_waits_contract pass."}}]
---

# BPR-NNNN: Address feedback's course reads Choose Existing… before Qt shows it

## Finding

`application_address_feedback_public_path` failed in the 0.6.0 build 176
macOS Release qualification, and in 1 of 6 macOS Debug runs on
2026-12-17, with:

`the press opens Author on Workflow with Choose Existing… and no folder
chooser: ATTENDED_ADDRESS_FEEDBACK_ASKED:chooser=0:mode=author:tab=Workflow:choose=0`

Only that assertion failed. The rest of the case passed, so the button
existed and its press worked. It just was not visible to the window when
the look read it.

The look (`step_attended_author_worktree` in `src/app/main.cpp`, stage 20)
pressed Address feedback and read the marker in the same 50 ms step tick.
`local_draft_workflow_area::rebuild()` builds a new worktree row whenever
the projection changes. When the row's parent is on screen,
`QLayout::addChildWidget` leaves the new row hidden and queues its show
(`_q_showIfNotHidden`) for the next event-loop pass. A probe in the step
tick found the row in that state (hidden, but not hidden on purpose) in
almost every run, usually at stage 0. Normally the queued show runs before
the stage 20 tick. When the step timer fires in the same pass as the
rebuild, which happens more often under load, the button reads as hidden.

Running stage 20 in the same tick as stage 0 reproduces this every time:
five of six cases printed exactly the reported marker.

The application behaves correctly. The row is shown in the next pass,
before anything is painted, so a person never sees the worktree row
without Choose Existing…. The look was reading the button too early.

## Change

- Stage 20 of the look presses Address feedback and moves to a new stage
  27. Stage 27 reads `ATTENDED_ADDRESS_FEEDBACK_ASKED` once no widget
  between Choose Existing… and the window still has a show pending
  (`show_pending`: hidden without `WA_WState_ExplicitShowHide`), then
  presses Choose Existing… as before.
- A button hidden on purpose does not count as pending, so it still reads
  `choose=0` and fails the course straight away. A missing button still
  fails the look with `ATTENDED_ADDRESS_FEEDBACK_FAILED`. The folder
  chooser count now lives in a namespace variable so it is kept across the
  two ticks and still covers everything from the press on.
- The composition contract's production app manifest digest is resealed
  to `b6352d9788cf03d8996c6e9df99c251891d279b356adcdcaa44d0a238079ec54`.
  The full-application and mutation-branch pins are unchanged.

No test assertion was weakened, and no fixed sleep was added. The look
waits for a Qt state on its existing step timer.

## Evidence

macOS (Apple silicon), dev preset (Debug), this branch:

- A diagnostic build (not committed) that ran stage 20 in stage 0's tick
  failed five of six cases with the reported marker. With the fix and
  stage 27 forced into the press's tick, every case reported the pending
  show, waited one pass and passed with `choose=1`.
- `address_feedback_public_path.py` passed 10 of 10 runs beside 8
  CPU-bound processes, on a machine whose load average was already about
  50. It also passed once through `ctest`.
- `coding-format-check`, `application_composition_source_contract`,
  `application_review_round_trip_composition_contract` and
  `test_waits_contract` pass.
