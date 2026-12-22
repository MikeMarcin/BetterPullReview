---
schema: "implement-rfc.card.v1"
id: "BPR-2705"
title: "Windows Debug: two courses assume a fast host and four are cut off before they finish"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
metadata: {"kind":"defect","found_by":"Release 0.6.0 build 192 (cfc72c70f), Windows Debug: failed in the full suite and 3 of 3 alone at --jobs 1; Windows Release, macOS and Ubuntu passed. qt_drawer_surfaces_fit_scale_100/125/200, application_discuss_top_public_path, application_rate_limit_render_recovery, application_review_tour_publication_fixed","related_cards":["BPR-2527","BPR-2530","BPR-2679","BPR-2704"],"release_tree_action":"Tests only. Debug-only watchdogs for four rows; Release limits unchanged"}
acceptance: [{"criterion":"AC1: each of the six failures is traced to its cause by a measurement on Windows Debug","outcome":"pass","revision":"fix/windows-debug-192","evidence":{"kind":"command","detail":"Windows PC, C:/bpr-winev/tombstone-flake at cb43cfa2d plus uncommitted diagnostics (not committed), windows-dev. Rate limit: gesture pairs ended 1131 to 2414 ms after the refusal, and requests went from 1 to 3 at the tenth pair, after the 2000 ms Retry-After. Fixed tour: both row labels held the expected text while their rows were hidden without an explicit hide; one more processEvents showed them and the course passed. Drawer sweeps and Discuss: run without a limit and with step times, every step finished and all four passed."}},{"criterion":"AC2: each of the six passes 3 of 3 alone on Windows Debug","outcome":"pass","revision":"fix/windows-debug-192","evidence":{"kind":"command","detail":"Windows PC, clone C:/bpr-winev/tombstone-flake at 5622cc505, windows-dev Debug, idle PC, ctest -C Debug -j 1, three rounds, all passed: qt_drawer_surfaces_fit_scale_100 460.7, 448.1, 454.4 s; _125 456.2, 456.8, 463.4 s; _200 466.2, 465.1, 467.7 s; application_discuss_top_public_path 94.3, 93.1, 93.1 s; application_rate_limit_render_recovery 65.3, 66.8, 66.0 s; application_review_tour_publication_fixed 25.9, 27.5, 23.4 s. Later edits to these files changed comments only."}},{"criterion":"AC3: the six pass on Windows Release with their limits unchanged","outcome":"pass","revision":"fix/windows-debug-192","evidence":{"kind":"command","detail":"Same clone and commit, Release, ctest -j 1, three rounds, all passed: application_discuss_top_public_path 11.9, 11.6, 11.6 s; application_rate_limit_render_recovery 34.7, 33.7, 35.9 s; application_review_tour_publication_fixed 14.6, 13.8, 14.1 s; qt_drawer_surfaces_fit_scale_100 39.4, 39.1, 39.0 s; _125 40.7, 40.6, 42.0 s; _200 43.6, 43.8, 43.8 s."}},{"criterion":"AC4: the change keeps the tree's gates","outcome":"pass","revision":"fix/windows-debug-192","evidence":{"kind":"command","detail":"clang-format 22 left the changed C++ files unchanged; scripts/verify_test_waits.py printed TEST_WAITS_OK; scripts/verify_architecture_boundaries.py reported 0 violations for both gates; scripts/verify_documentation.py printed DOCUMENTATION_OK with the placeholders replaced by stand-in IDs in a copy of the tree. No changed file is in tests/workbench_case_inventory.json."}}]
---

# BPR-2705: Windows Debug course races and watchdogs

## `application_rate_limit_render_recovery`: the cooldown ended first

The course sends ten Refresh and Open pairs and requires that none reaches the
wire during a 2 s Retry-After. Measured from the refusal, the first pair ended
at 1.1 s (the course first renders Settings) and each pair took about 0.15 s.
The seventh pair ended just after 2.0 s and the last at 2.4 s, when the wire request
count went from 1 to 3. The application was right to send them: the cooldown
was over. In Release the ten pairs fit.

Scenarios 1 and 2 now serve a 6 s Retry-After, the length scenario 3's reset
already had ([[BPR-2530]]). The course also checks that the gestures ended
inside the cooldown, so a host too slow for it says so instead of blaming the
application. The zero-request check is unchanged.

## `application_review_tour_publication_fixed`: the rows were one turn away

The course waited for the agent's proposal and then read each stop's row at
once. Both labels held the right text, but their rows were still hidden. A
layout shows a widget added to a visible parent by a queued event. The course's
wait gives a turn of the event loop 20 ms; in Debug, building the notice takes
longer, so the queued event was left for the next turn. One more turn showed
both rows, and the rest of the course passed. The user sees the same rows one
turn later, so the product is right.

The wait now also requires each stop's row. The text checks are unchanged.

## The drawer sweeps and `application_discuss_top_public_path`: slow, not hung

Without a limit, every step finished and all four passed:

| Row | Release, build 192 | Debug, alone (three rounds) | Old Debug limit |
|---|---|---|---|
| `qt_drawer_surfaces_fit_scale_100` | 89 s | 448 to 461 s | 300 s |
| `qt_drawer_surfaces_fit_scale_125` | 114 s | 456 to 463 s | 300 s |
| `qt_drawer_surfaces_fit_scale_200` | 127 s | 465 to 468 s | 300 s |
| `application_discuss_top_public_path` | 16 s | 93 to 94 s | 90 s |

With 8-wide builds running beside them, the drawer rows took 503, 567 and
941 s. At scale 100 the Author drawer took 216 s of the 503, and no section
stalled. The Discuss course applies a theme 15 times; each application that
changed the theme took 3 to 12 s in Debug.

The Debug-only watchdog is now 1200 s for the drawer rows (300 s otherwise)
and 600 s for the Discuss row (90 s otherwise), as [[BPR-2527]] did for
similar rows. No optimized limit and no check changed. The drawer rows had
reached 300 s, and the Discuss row 90 s, in every Windows Debug qualification
kept since build 183.
