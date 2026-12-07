---
schema: "implement-rfc.card.v1"
id: "BPR-2528"
title: "Windows Debug composed drawer fit courses do not reach composed-drawer-fit:pass"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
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
