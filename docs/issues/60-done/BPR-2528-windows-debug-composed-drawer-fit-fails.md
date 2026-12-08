---
schema: "implement-rfc.card.v1"
id: "BPR-2528"
title: "Windows Debug composed drawer fit courses do not reach composed-drawer-fit:pass"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
acceptance: [{"criterion":"Failing message read and cause named","outcome":"pass","revision":"adb14fa71","evidence":{"kind":"artifact","detail":"Build 151 and 001daaa52 Windows Debug logs: one fault, tour-stop-chat-suggestion at 280 cut off by a 240x51 card; cause a judge before the deferred fit finished (fixed 60 ms settle). C:\\bpr-winev\\evidence\\dbgrows\\lasttest-1.log"}},{"criterion":"Both courses print composed-drawer-fit:pass in Windows Debug","outcome":"pass","revision":"adb14fa71","evidence":{"kind":"command","command":"ctest --preset windows-dev -R '^application_composed_drawer_fit_scale_(100|200)$' -j 1 on JaegAW (interactive session)","detail":"Debug 260.50 s and 308.02 s, 67 states, 0 faults, composed-drawer-fit:pass; Release 130.97 s and 130.12 s. C:\\bpr-winev\\evidence\\dbgdrawer\\ctest-1.log, reldrawer\\ctest-1.log"}}]
---

# BPR-2528: Windows Debug composed drawer fit courses do not reach composed-drawer-fit:pass

## Finding

`application_composed_drawer_fit_scale_100` and `_scale_200` fail
consistently in Windows Debug (Release passes): about 228 s, no
`composed-drawer-fit:pass` line
(`tests/end_to_end/composed_drawer_fit_public_path.cpp`).

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

## Investigation so far (2026-12-07, from source only)

An earlier implementer's note: if the proposed change's card is shown but its
choices row is not, the cause may be product behaviour, not the course. In
`src/adapters/qt/src/item_side_chat.cpp` the choices row
(`itemSideChatEditScope`) is `choice->setVisible(both)`: it is shown only
when `core::finding_edit_scopes` offers `finding_and_comment`. The course's
check "the proposed change shows its choices, Apply and Discard in the
drawer" (about line 1667) would then fail for a proposal that changes only one
of finding or comment. Whether a single-part proposal should still show the
row (one checked box) or the course should expect none is a product question.
The Windows logs, which hold the exact failing check or fault list, were not
read from this Mac.

## Acceptance

- Read the failing message or `composed-drawer-fit:reported` faults from the
  Debug log and name the cause.
- If it is the choices row, ask the owner (one Accept/Reject question) whether
  a proposal with one part shows its choices; implement the answer.
- Otherwise fix the course or product; if it is only Debug time, give it a
  bounded Debug watchdog.
- Both courses print `composed-drawer-fit:pass` in Windows Debug.

## Diagnosis (2026-12-07, from source on a Mac)

The Windows logs are on the qualification station and were not reachable
from this Mac, so the failing message was not read; the cause below is the
one Debug-only path the source shows.

- The choices row is not it. The course asks "move it to line 13": a move
  changes `Place`, which `finding_edit_changes::finding()` and `comment()`
  both count, so `finding_edit_scopes` always offers `finding_and_comment`
  and the row is shown. The proposal is the fixture's and the same in Debug
  and Release, and Release passes.
- What differs in Debug is how long a look takes. Two states are judged
  while a "Take your time" turn runs: `agent-queue` (then "the slow turn
  still ran while the drawer was dragged") and `tour-stop-chat-queue`
  (then "the stop's slow turn still ran while the column was dragged").
  That turn is twenty one-second steps; each state's sweep drags the drawer
  through 280, 300, 340 and 420 px and the narrowest window and judges each.
  Inferred, not read from the log: in Windows Debug the sweep outlasts
  twenty seconds, the turn ends and the `expect` throws: no `composed-drawer-fit:pass`, about 228 s in, well under
  the 420 s CTest timeout. Release sweeps inside the twenty seconds.
- The course's `hold-turns` file, made for exactly this ("a state that only
  shows while a turn runs is judged at every width however long that
  takes"), did not hold these turns: the fixture agent waited on it only in
  `pause()`, and the kept `claude` connection the application runs makes a
  slow turn of `slow_step()`s with no pause between them.

## Fix

- `tests/support/fixture_agent_main.cpp`: `slow_step()` waits on
  `hold-turns` as `pause()` does (`wait_while_held()`, two minutes at most),
  so a held slow turn is held on every path (kept connection, one-shot,
  Codex, ACP).
- `tests/end_to_end/composed_drawer_fit_public_path.cpp`: both slow turns
  are held (`hold_turns()`) before they are asked and released once their
  running states are judged, before the queued follow-ups are awaited, as
  the draft and New session states already were.
- `tests/scripts/fixture_agent_tests.py` (`fixture_agent_answers`): a slow
  turn on the kept connection gives no result while `hold-turns` stands and
  answers once it is gone.

## Remaining (Windows)

The last acceptance line needs the Windows qualification station: run
`application_composed_drawer_fit_scale_100` and `_scale_200` in Windows Debug
(and Release, unchanged expectation) on this branch's commit and see
`composed-drawer-fit:pass`. If either still fails, read its
`composed-drawer-fit:` message and `FAULT:` lines from that log; this card's
diagnosis then did not find the cause. The card stays In Progress until then.

## The Windows failure, read (2026-12-07)

The build 151 Debug log
(`C:\BetterPullReview-release-v055\evidence\qualification151\debug\ctest.log`,
lines 1282 and 1640) names one fault in both rows, not a turn that ended:

```text
FAULT: tour-stop-chat-suggestion at 280 (drawer 280): cut off: QPushButton 'tourSideChatAccept' "Accept"'s face (152,38 80x22) is cut by QWidget, which is 240x51; QToolButton 'tourSideChatEdit''s face (12,38 24x23) is cut by QWidget, which is 240x51; QToolButton 'tourSideChatDiscard''s face (42,38 24x23) is cut by QWidget, which is 240x51
composed-drawer-fit: 67 states, 1 faults, 63 transcript edges drawn, dpr 1, offscreen/fusion
```

The same fault, at the same geometry, came back on Windows Debug at
`001daaa52` (this lane's hold-turns fix included;
`C:\bpr-winev\evidence\dbgrows\lasttest-1.log`), while Windows Release passed
(112.11 and 113.50 s, `relrows\ctest-1.log`). So the slow-turn diagnosis
above was not the cause.

Cause: the course judged the suggestion's card before its layout had
finished. The state is judged first at 280 px, right after the drag from
the drawer's own width. A width change is laid out over several event-loop
turns: the layout, then the tour chat's deferred `fit()` of its texts
(`QTimer::singleShot(0)` from the viewport's resize and each reader's height
observer), then the layout again. The course's `settle()` ran the loop for a
fixed 60 ms; a Debug turn on Windows is slow enough that the 60 ms ended
between those turns, with the card still at its old 51 px height under a
row that its new text had pushed to y = 38. Only the first width faulted;
the later widths, judged after more settles, did not.

## Fix (test only)

`tests/end_to_end/composed_drawer_fit_public_path.cpp`: every surface is
judged once its layout holds still (`settle_until_still`: settle until two
settles in a row leave every visible part where it was, at most 5 s),
instead of after one 60 ms settle. A cut that remains is still a fault, and
the course now also prints `composed-drawer-fit:recheck … still cut after a
further 2 s: 0|1`, which says whether a future cut was a layout on its way
or where the layout rests. No product code, limit or state changed.

## Windows evidence after the fix (2026-12-07)

JaegAW, `windows-dev` tree (Visual Studio 18 2026, MSVC 14.51) at
`adb14fa71`, in the owner's interactive session through a scheduled task,
`ctest --preset <preset> -R "^application_composed_drawer_fit_scale_(100|200)$" -j 1`:

| Row | Debug (`windows-dev`) | Release (`windows-qualification-release`) |
|---|---|---|
| `application_composed_drawer_fit_scale_100` | Passed, 260.50 s, 67 states, 0 faults | Passed, 130.97 s |
| `application_composed_drawer_fit_scale_200` | Passed, 308.02 s, 67 states, 0 faults | Passed, 130.12 s |

Both print `composed-drawer-fit:pass`. Logs:
`C:\bpr-winev\evidence\dbgdrawer\ctest-1.log` and `dbgdrawer\lasttest-1.log`
(Debug), `C:\bpr-winev\evidence\reldrawer\ctest-1.log` (Release). Debug's
308 s is inside the row's 420 s timeout.

Not run: the changed course on macOS (this lane had no Mac build tree; the
shared disk is tight). The change only waits longer before judging, so it should not turn a
Mac pass into a fault; the next Mac `dev` run of the two rows
confirms it.
