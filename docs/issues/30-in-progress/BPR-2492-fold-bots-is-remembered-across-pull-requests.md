---
schema: "implement-rfc.card.v1"
id: "BPR-2492"
title: "Fold bots is remembered across pull requests, as Only new and Hide resolved are"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","reservation":"docs/issues/_reservations/BPR-2492--BPR-2492--88e2dc8377ab.json","origin":"owner, 2026-12-03: the Discuss \"Fold bots\" toggle must be remembered between pull requests, \"same as all other filter options\"","related":["BPR-1844","BPR-2171","BPR-2489","BPR-2471"],"frontend_design":"not loaded: no layout, wording or colour changes; only what Discuss opens with"}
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
