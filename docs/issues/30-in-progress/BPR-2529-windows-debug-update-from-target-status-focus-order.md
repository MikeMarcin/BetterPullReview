---
schema: "implement-rfc.card.v1"
id: "BPR-2529"
title: "Update from target's Status action is not after the conflict row in Windows Debug"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
---

# BPR-2529: Update from target's Status action is not after the conflict row in Windows Debug

## Finding

`application_update_from_target_public_path` fails consistently in Windows
Debug (Release passes this build) in about 6 s at "the Status action follows
the conflict in the drawer and in keyboard order"
(`tests/end_to_end/update_from_target_public_path.cpp`, line 116). It also
failed on build 145 (Release) and build 148 (Debug).

Evidence (build 151, 2026-12-07), Windows qualification station:
`C:\BetterPullReview-release-v055\evidence\qualification151\release-qualification.log`,
`C:\BetterPullReview-release-v055\evidence\qualification151\debug-qualification.log`,
and the solo serial reruns (up to three each)
`C:\BetterPullReview-release-v055\evidence\rerun151\release\ctest.log` and
`C:\BetterPullReview-release-v055\evidence\rerun151\debug\ctest.log`.

## Investigation so far (2026-12-07, from source only)

The check is a single `expect`, not a `wait`: the conflict row must be
visible, share the press's parent, lie above it and have
`nextInFocusChain() == press`. The preceding wait only waits for the press
to fit the visible drawer. If the Status drawer builds the conflict row after
the press, or rebuilds it while the workspace check runs, the focus chain can
put another widget between them. Three builds, both configurations, make a
real keyboard-order defect plausible rather than a slow-host race.

## Acceptance

- Record which of the four conditions fails on Windows (split the
  `expect` or log each).
- If keyboard order is wrong, fix the drawer so the conflict row precedes the
  action in the focus chain whenever both are shown (`setTabOrder` after
  every rebuild), with a check that holds after a rebuild.
- If it is a settle race only, wait for the settled projection before the
  check.
- The course passes in Windows Debug and Release and on macOS.
