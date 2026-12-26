---
schema: "implement-rfc.card.v1"
id: "BPR-2707"
title: "Windows Debug: the composed GitHub and conversation-reveal courses run at their time limits"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
metadata: {"kind":"defect","found_by":"Release 0.6.0 build 193 (0dbbb89e4), Windows Debug: both rows timed out in the full suite (4 jobs), and alone at --jobs 1 they ran at their limits; Windows Release passed 1203 of 1203. qt_composed_github_scale_200, qt_workbench_conversation_reveal","related_cards":["BPR-2527","BPR-2705"],"release_tree_action":"Tests only. Debug-only watchdogs for four rows; Release limits unchanged"}
acceptance: [{"criterion":"AC1: measurements show the courses are slow in Windows Debug, not hung","outcome":"pass","revision":"0dbbb89e4","evidence":{"kind":"command","detail":"Windows PC, windows-dev Debug, build 193 (0dbbb89e4), ctest --jobs 1, three rounds under the old limits: qt_composed_github_scale_200 timed out at 120.03 s, passed at 118.25 s, timed out at 120.03 s; qt_workbench_conversation_reveal passed at 59.83, 59.00 and 58.53 s. A pass means every check ran. The sibling scales' times come from the kept full Debug qualification logs of builds 190, 192 and 193 (table below)."}},{"criterion":"AC2: the four rows get a 600 s watchdog in Debug only; every other limit and every check is unchanged","outcome":"pass","revision":"fix/debug-watchdogs-193","evidence":{"kind":"command","detail":"macOS, cmake --preset dev (Debug) and cmake --preset qualification-release (Release), then ctest --show-only=json-v1 on each graph: qt_composed_github_scale_100, _125 and _200 have TIMEOUT 600 in Debug and 120 in Release; qt_workbench_conversation_reveal has 600 and 60. The diff changes no other row and no test source. Nothing was built and no course was run."}},{"criterion":"AC3: the change keeps the tree's gates","outcome":"pass","revision":"fix/debug-watchdogs-193","evidence":{"kind":"command","detail":"scripts/verify_test_waits.py printed TEST_WAITS_OK; scripts/verify_documentation.py --root . printed DOCUMENTATION_OK with the placeholder replaced by a stand-in ID in a copy of the tree. No C++ changed, so clang-format had nothing to check."}},{"criterion":"AC4: the four rows pass on Windows Debug inside the new limits","outcome":"pending","revision":"next Windows Debug qualification","evidence":{"kind":"command","detail":"Not run: the Windows PC was packaging release 0.6.0. The new limits have not been run on Windows in either configuration."}}]
---

# BPR-2707: Windows Debug watchdogs for the composed GitHub and conversation-reveal courses

## Slow, not hung

In Windows Debug these courses need almost exactly the time their limits allow,
so ordinary variation decides whether they pass. When one fits, it finishes
every check. Times in seconds:

| Row | Old limit | Debug, build 190 | Debug, build 192 | Debug, build 193 | Debug, build 193 alone (three rounds) | Release, build 192 |
|---|---|---|---|---|---|---|
| `qt_composed_github_scale_100` | 120 | 118.64 | 114.42 | 112.73 | not run | 13.92 |
| `qt_composed_github_scale_125` | 120 | timed out | 111.99 | 115.18 | not run | 14.72 |
| `qt_composed_github_scale_200` | 120 | timed out | 117.66 | timed out | timed out, 118.25, timed out | 17.09 |
| `qt_workbench_conversation_reveal` | 60 | timed out | 58.20 | timed out | 59.83, 59.00, 58.53 | 7.52 |

The columns without "alone" are full-suite runs.

## The change

All four rows now have a 600 s watchdog in Debug, written as [[BPR-2527]] and
[[BPR-2705]] wrote theirs. Every other configuration keeps 120 s and 60 s. No
check changed. 600 s is the limit those cards gave their rows with 60 s and
90 s limits, and is about five times the slowest completed run here.

Scales 100 and 125 are included although build 193 reported only scale 200.
They run the same executable with the same checks and had the same 120 s
limit. Scale 125 already timed out in build 190, and scale 100 came within
1.4 s of the limit there.

No other row was raised.

## Not verified

The new limits have not been run on Windows: the PC was packaging the release.
The next Windows Debug qualification should record the four times here. A row
that reaches 600 s should be diagnosed as a possible hang, not given a larger
limit.
