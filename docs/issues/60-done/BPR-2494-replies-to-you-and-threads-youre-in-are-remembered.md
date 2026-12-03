---
schema: "implement-rfc.card.v1"
id: "BPR-2494"
title: "Replies to you and Threads you're in are remembered across pull requests, as Discuss's other filters are"
status: "Done"
rfcs: []
depends_on: ["BPR-2492"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","reservation":"docs/issues/_reservations/BPR-2494--BPR-2494--d8417703c386.json","origin":"owner, 2026-12-03: Discuss's filters remembered between pull requests, \"same as all other filter options\"; coordinator follow-up to BPR-2492 extending it to Replies to you and Threads you're in","related":["BPR-1844","BPR-2492","BPR-2471","BPR-2171"],"frontend_design":"not loaded: no layout, wording or colour changes; only what Discuss opens with"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"54e9d8dba","evidence":{"kind":"command","command":"ctest --preset dev -R '^core_view_filter_memory$'","detail":"test_replies_and_mine_are_remembered: chosen in Discuss, remembered, opens the next pull request, round-trips the stored row. Bits 8, 16 and 31 fixed; 7 reads with both off; 32 and -1 unknown; damaged 32 degrades only Discuss."}},{"criterion":"AC2","outcome":"pass","revision":"54e9d8dba","evidence":{"kind":"command","command":"ctest --preset dev -R '^sqlite_view_filter_memory_store$'","detail":"Hide resolved, Fold bots, Replies to you and Threads you're in round-trip through view-filters.sqlite3; discuss=64 degrades only Discuss and is repaired."}},{"criterion":"AC3","outcome":"pass","revision":"54e9d8dba","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_github_conversation_panel$|^qt_view_filter_memory_window$'","detail":"Panel: a press of Replies to you or Threads you're in is told with the flag; off is told; show_replies_to_me tells nothing; open_with_filters with either on opens it on with the list filtered and tells nothing. Window: two presses remembered as Discuss's choice; the next pull request opens with both on and the list filtered; Replies to you turned off is remembered and the next opens so."}},{"criterion":"AC4","outcome":"pass","revision":"54e9d8dba","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_composed_github_scale_100|application_profile_multi_window_public_path|application_discuss_busy_public_path|application_replies_to_me_public_path|application_threads_im_in_public_path)$'; format_check.py; tidy.py --warnings-as-errors; verify_documentation.py --root .","detail":"Five composed courses pass; clang-format 22.1.8 check passed; clang-tidy passed on the six changed TUs; DOCUMENTATION_OK."}}]
---

# BPR-2494: Replies to you and Threads you're in are remembered

## Request

The owner, 2026-12-03, on Fold bots: remembered between pull requests, "same
as all other filter options". [[BPR-2492]] did Fold bots. Replies to you
([[BPR-2171]] era, the Overview's replies) and [[BPR-2471]] Threads you're in
were still per pull request; this card remembers them too, so every filter
chip in Discuss's band opens the next pull request as last pressed.

## Interpretation

- Same owner and rules as [[BPR-1844]] and [[BPR-2492]]: `view_filter_choice`
  gains `RepliesToMe` and `Mine`, Discuss's alone; stored as bits 3 and 4 of
  Discuss's value within version 1 (values 0 to 31). An older build reads
  such a value as unknown, leaves only Discuss unremembered and repairs it.
- Remembered on the reviewer's own press of either chip, or Clear filters.
  The window's own changes are not remembered: the Overview's replies row
  (Replies to you on, Threads you're in off), a count's drill-down, and a
  thread asked for that a filter would hide.
- Opening: `clear()` turns both off while the next pull request loads;
  Discuss entered then shows the window's opening choice (the reviewer's last
  Discuss press in this window); the window applies the profile's memory when
  the pull request is adopted (`open_with_filters`).
- A consequence for the owner to know: with Replies to you remembered on, a
  pull request with no reply waiting opens Discuss on "No new replies to you.
  Clear filters to show every thread." (and Threads you're in on, a pull
  request I never posted in, on "You have not commented in any thread here.").

## Acceptance

- AC1. Core: both are chosen, remembered, open the next pull request and
  round-trip through the stored row (bits 8 and 16, 31 for all); values 0 to
  7 read with them off; 32 and above are unknown.
- AC2. Store: Discuss's value with both round-trips through
  `view-filters.sqlite3`; an unknown value (64) degrades only Discuss.
- AC3. Qt: a press of either chip is told as Discuss's choice; the Overview's
  replies row, a drill-down and the route are not; the next pull request opens
  with them as remembered, on or off, the chips and the list agreeing, through
  two real `workbench_window`s' memory.
- AC4. Composed Discuss, replies, threads-I'm-in and multi-window courses
  pass; format, tidy and the documentation gate.
