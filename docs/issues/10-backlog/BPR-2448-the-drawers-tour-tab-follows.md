---
schema: "implement-rfc.card.v1"
id: "BPR-2448"
title: "The drawer's Tour tab follows: no writer's controls, Edit tour for the author, shown only where there is a tour or an author"
status: "Backlog"
rfcs: ["RFC-BPR-0133"]
depends_on: ["BPR-2447"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json","stage":"3","covers":["AC04"],"origin":"RFC-BPR-0133; owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0"}
---

# BPR-2448: The drawer's Tour tab follows: no writer's controls, Edit tour for the author, shown only where there is a tour or an author

[RFC-BPR-0133](../../rfcs/RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md), stage 3; covers AC04.

## Scope

- Beside a file's or a report's tab the drawer's Tour tab is the follower:
  the stops as rings on the line, the current stop's explanation, Previous
  and the next stop, Load selected GitHub tour when GitHub offers one. No
  Draft Tour, Add stop, pencil, trash, proposal, chat or Publish….
- Accept stays the author's and is offered there. Edit tour (the author
  only) opens the tab at the current stop.
- The Tour tab shows as `core::decide_tour_drawer_content` says: a tour to
  follow shows it; the author with no tour sees one sentence and Prepare
  review tour; anyone else with no tour has no Tour tab.

## Acceptance

- **AC1:** Qt tests: none of the writer's controls is visible to anyone in
  the follower; arriving at a stop asks for its code; Edit tour is the
  author's and opens the tab at that stop; the tab is absent for a
  non-author with no tour.
- **AC2:** the fit sweep holds the follower and the invitation.
