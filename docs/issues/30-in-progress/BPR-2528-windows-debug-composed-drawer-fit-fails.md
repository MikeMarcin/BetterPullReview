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
