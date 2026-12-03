---
schema: "implement-rfc.card.v1"
id: "BPR-2492"
title: "Fold bots is remembered across pull requests, as Only new and Hide resolved are"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","reservation":"docs/issues/_reservations/BPR-2492--BPR-2492--88e2dc8377ab.json","origin":"owner, 2026-12-03: the Discuss \"Fold bots\" toggle must be remembered between pull requests, \"same as all other filter options\"","related":["BPR-1844","BPR-2171","BPR-2489","BPR-2471"],"frontend_design":"not loaded: no layout, wording or colour changes; only what Discuss opens with"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"b9b628489","evidence":{"kind":"command","command":"ctest --preset dev -R '^core_view_filter_memory$'","detail":"test_fold_bots_is_remembered: chosen in Discuss, remembered, opens the next pull request, round-trips through the stored row; turned off, remembered off. Stored bits 4 and 7 fixed; 3 reads with Fold bots off; 8 and -1 unknown; an unknown value (8) degrades only its view."}},{"criterion":"AC2","outcome":"pass","revision":"b9b628489","evidence":{"kind":"command","command":"ctest --preset dev -R '^sqlite_view_filter_memory_store$'","detail":"Discuss's Hide resolved with Fold bots round-trips through view-filters.sqlite3 across reopen, unrecovered and writable; written off again it reads back off."}},{"criterion":"AC3","outcome":"pass","revision":"b9b628489","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_github_conversation_panel$|^qt_view_filter_memory_window$'","detail":"Panel test_fold_bots_folds_whenever_its_chip_is_on: a press is told as Discuss's choice with FoldBots; after clear() with Discuss entered before adopt the next pull request folds as last chosen, and still after open_with_filters(on); open_with_filters(off) opens off with chip and list agreeing; Clear filters is told off. Window test_fold_bots_is_remembered_for_the_next_pull_request: two workbench_windows over one memory; the press is remembered; the other open window keeps its own; the next pull request opens on with cards()->filters().FoldBots; a Review's Comments press holds no Fold bots and leaves Discuss's; the other window turning it off makes the first window's next pull request open off."}},{"criterion":"AC4","outcome":"pass","revision":"b9b628489","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_composed_github_scale_100|application_profile_multi_window_public_path|application_discuss_busy_public_path|application_replies_to_me_public_path)$'; _coding-standard/scripts/format_check.py and tidy.py --warnings-as-errors on the changed files; python3 scripts/verify_documentation.py --root .","detail":"All four composed courses pass; clang-format 22.1.8 check passed; clang-tidy passed on the six changed translation units; DOCUMENTATION_OK."}}]
---

# BPR-2492: Fold bots is remembered across pull requests

## The owner's words

2026-12-03: the Discuss "Fold bots" toggle must be remembered between pull
requests, "same as all other filter options".

## Interpretation

- [[BPR-1844]] remembers Only new and Hide resolved for Discuss, Threads and
  Review's Comments, in the profile's `state/v1/view-filters.sqlite3`, through
  `core/view_filter_memory.hpp`, `view_filter_memory_host` and the window.
  [[BPR-2171]] made Fold bots per window and off on each pull request.
  Fold bots now goes through the same owner: `view_filter_choice` gains
  `FoldBots`, Discuss's alone (Threads and Review's Comments never choose it).
- Same rules as the other two: read when a window opens a pull request,
  written on the reviewer's own press of Fold bots or Clear filters, last
  writer wins, never pushed into an open window, windows diverge.
- Stored as bit 2 of Discuss's value within version 1 (values 0 to 7). A
  build before this one reads a value with bit 2 as unknown, leaves only that
  view unremembered and repairs it on its next write, as BPR-1844 specifies
  for an unknown value. A version bump would instead have made every
  existing memory read as obsolete.
- Still loading ([[BPR-2489]]): `clear()` turns the chip off while the next
  pull request loads; Discuss entered then shows the window's opening choice,
  which now follows the reviewer's last Discuss press in this window, and the
  window applies the profile's memory once the pull request is adopted
  (`open_with_filters`). Either way the list takes what the chip says.
- Not changed: Replies to you and [[BPR-2471]] Threads you're in stay per pull
  request (the owner's example named Threads you're in as remembered; it is
  not, and this card does not change it).

## Acceptance

- AC1. Core: Fold bots is chosen, remembered, opens the next pull request,
  round-trips through the stored value (bit 2) and a relaunch; values 0 to 3
  read with it off; 8 and above are unknown.
- AC2. Store: Discuss's Fold bots round-trips through `view-filters.sqlite3`.
- AC3. Qt: pressing Fold bots is told as Discuss's choice; the next pull
  request opens with it, on or off, the chip and the list agreeing, with
  Discuss entered while the pull request loads and with it shown as it opens;
  an open window is never pushed; Clear filters remembers it off; Review's
  Comments' choice holds no Fold bots.
- AC4. The composed courses that cover Discuss's chips and multi-window
  memory still pass; format, tidy and the documentation gate.
