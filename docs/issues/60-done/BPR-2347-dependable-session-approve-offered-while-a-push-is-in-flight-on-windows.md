---
schema: "implement-rfc.card.v1"
id: "BPR-2347"
title: "The dependable-session course once saw Approve offered while a push was in flight on Windows"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2346--BPR-2347--8f9f14ff6fa8.json","origin":"BPR-2215 known 0.5.0 intermittent, waived by the owner's standing rule (2026-11-21)","related_cards":["BPR-2215"]}
acceptance: [{"criterion":"Log the push state at the Approve check","outcome":"pass","revision":"743b0c76a","evidence":{"kind":"artifact","detail":"tests/end_to_end/dependable_session_public_path_tests.cpp prints dependable-session:not-offered with home, shown PR, confirmed and sent state when the bounded wait runs out"}},{"criterion":"Reproduce on Windows","outcome":"pass","revision":"743b0c76a","evidence":{"kind":"command","command":"ctest --preset windows-qualification-release|windows-dev -R ^application_dependable_session_public_path$ repeated on JaegAW","detail":"Release 10/10 and Debug 5/5 passed; no recurrence (C:\\bpr-winev\\evidence\\relflaky, dbgflaky)"}}]
---

# BPR-2347: The dependable-session course once saw Approve offered while a push was in flight on Windows

## Finding

In the comprehensive Release suite at build 73 (`3b68c7dec`) on the Windows
qualification PC, `application_dependable_session_public_path` failed once:
"FAILED: #18's Approve is offered while a push is in flight". Run alone three
times on the same build in the same interactive context it passed each time.

## Next step

Decide whether Approve can be offered during a push in flight (a product
race) or the course observes too early, and log the push state at the check.

## Windows round (2026-12-07): logged, not reproduced

743b0c76a (001daaa52 before the rebase) gives the course's Approve wait a
60 s bound. If the wait runs out, the course prints `dependable-session:not-offered`
with these fields:
- `waited_ms`
- whether Home is shown, and whether it is finishing
- the pull request number shown
- whether Approve is confirmed
- whether the push was sent

It also records an observation before the expectation fails, so a
recurrence names the push state at the check.

Station JaegAW, offscreen QPA through an interactive scheduled task:

| Configuration | Commit (pre-rebase) | Runs | Result | Log |
|---|---|---|---|---|
| Release | adb14fa71 | 10 | 10 passed, 15.5-19.4 s | `C:\bpr-winev\evidence\relflaky\` |
| Debug | 8b8f4e596 | 5 | 5 passed, 31.1-32.8 s | `C:\bpr-winev\evidence\dbgflaky\` |

The failure did not recur in 15 runs, so the race-or-early-check question
stays unanswered. The logging is in place to answer it from the next
failure's own line.
