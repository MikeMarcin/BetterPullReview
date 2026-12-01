---
schema: "implement-rfc.card.v1"
id: "BPR-2452"
title: "Composed courses, fit sweeps and documents for the tab, the follower and the chats' pages; saved drafts and chats open as they were"
status: "Backlog"
rfcs: ["RFC-BPR-0133"]
depends_on: ["BPR-2447", "BPR-2448", "BPR-2449", "BPR-2451"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json","stage":"6","covers":["AC07","AC09"],"origin":"RFC-BPR-0133; owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0"}
---

# BPR-2452: Composed courses, fit sweeps and documents for the tab, the follower and the chats' pages; saved drafts and chats open as they were

[RFC-BPR-0133](../../rfcs/RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md), stage 6; covers AC07, AC09.

## Scope

- The composed drawer course loses the Tour tab's writing states and its
  chat column's states and gains the follower's states, the three pages of
  the tour's chats in the drawer and the tab at the window's narrowest
  centre. No state is dropped without its replacement in the same change.
- The fit sweeps hold the new drawer states at scale 100, 125 and 200.
- A draft and its chats saved before this change open in the tab and the
  drawer with their stops, acceptance, proposals and turns (AC07).
- Documents: `docs/architecture/review-tours.md`,
  `docs/ux/workbench-specification.md`, `docs/ux/ai-experience.md`,
  `src/adapters/qt/AGENTS.md`.

## Acceptance

- **AC1:** `application_composed_drawer_fit_scale_100`, `_200` and `_cocoa`
  pass with the new states listed as reached.
- **AC2:** `qt_drawer_surfaces_fit_scale_100/125/200` pass.
- **AC3:** a stored draft with chats from before the change opens with
  every stop, acceptance and turn.
- **AC4:** the documentation gate passes.
