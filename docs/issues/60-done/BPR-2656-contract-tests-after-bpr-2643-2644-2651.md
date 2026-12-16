---
schema: "implement-rfc.card.v1"
id: "BPR-2656"
title: "Four contract tests fail on main after BPR-2643, BPR-2644 and BPR-2651, so the 0.6.0 macOS comprehensive qualification of build 171 stops"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2656--BPR-2656--b83ae98e472e.json","found_by":"0.6.0 release build 171 (03d6a25d5), macOS comprehensive qualification","related_cards":["BPR-2536","BPR-2636","BPR-2643","BPR-2644","BPR-2651"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"ctest --preset dev -R 'architecture_boundaries|command_correctness_registry_contract|test_waits_contract|qualification_case_inventory_contract' passes 4/4; build 171 failed all four."}},{"criterion":"AC2","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"macOS dev preset: qt_drawer_surfaces_fit_scale_100/125/200 (the Feedback report Find course), application_feedback_evaluation_desktop_public_path, large_review_counter_controls and application_large_review_timing_control pass; application_large_review_timing_control with BPR_LARGE_REVIEW_STALL_TRACE=5 still records and prints its stall trace."}}]
---

# BPR-2656: Contract tests after BPR-2643, BPR-2644 and BPR-2651

## What is wrong

Release build 171 failed four contract tests on macOS:

- `architecture_boundaries`: BPR-2643's `report_page_find.cpp` read a rich
  label's words through a plain `QTextDocument`, whose default
  `loadResource` resolves what the HTML names. The Feedback report's labels
  carry agent- and GitHub-written text.
- `command_correctness_registry_contract` and
  `qualification_case_inventory_contract`: BPR-2644 added
  `test_the_tours_tab_is_authors` to `workbench_window_tests.cpp`, after
  `test_the_tours_tab_has_a_visible_way_out` in both the default run and
  `--tour-way-out`, without updating `tests/workbench_case_inventory.json`
  (BPR-2653 then changed the file again), so its case lists and source
  digest were stale.
- `test_waits_contract`: BPR-2651's stall trace in
  `large_review_native_memory.cpp` added two `sleep_for` lines (the
  watcher's 1 ms period and the take's wait for a pending signal) above
  the file's ratchet of one.

## Fix

- The Find reads the label's HTML over `detail::markdown_document`, the
  Markdown readers' document that loads no resource. The words it returns
  are the same.
- The inventory gains the case in both lists and the current digest. The
  default run counts 139 cases (was 138) and the qualification fixture's
  case occurrences 274 (was 273), the workbench default row's one more.
- Both samplers, BPR-1598's scheduling-wait sampler and BPR-2651's stall
  watcher, are paced by `sample_pace`: a wait that ends on the thread's
  stop request, with the 1 ms period as its bound, so a stopping sampler
  leaves at once. The take waits on `Pending` itself, yielding so the
  watcher's signal is delivered, bounded at 50 ms as before. It runs no
  event loop, so `wait_for_state`, which would run product work while the
  trace is read and fail at its ceiling, is not the wait it needs. The file
  holds no fixed sleep any more and its ratchet entry is removed.
