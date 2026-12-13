---
schema: "implement-rfc.card.v1"
id: "BPR-2585"
title: "Empty-desktop native menu bar course passes in an Aqua session"
status: "Parked"
parked_on: "human-review"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2585--BPR-2585--17eb54a1701f.json","origin":"found while checking BPR-1271 on 2026-12-08","milestone_plan":{"id":"bpr-2585-empty-desktop-menu","path":"docs/rfcs/plans/bpr-2585-empty-desktop-menu/milestone-plan.json"}}
---

# BPR-2585: Empty-desktop native menu bar course passes in an Aqua session

## Finding

`application_profile_empty_desktop_native_menu_bar` failed on main at "every
declared Pull Request command is offered in order with no window open". Its
expected list held every window command except draft state, so BPR-2105's
Address Feedback, hidden until offered on both the window and the desktop bar
since 8b6564cdf, was expected on the windowless bar. Commit 90c06039b leaves it
out too, and `qt_profiles_settings_panel` now checks offscreen that the bar
hides exactly those two commands (it fails with the list cut back).

## Acceptance

- [x] The offscreen check in `qt_profiles_settings_panel` passes.
- [ ] The native course passes in an Aqua session. It opens real windows and
  drives the Dock, so it never runs on the owner's live desktop; it needs the
  owner or a station with its own session:
  `ctest --preset dev -R '^application_profile_empty_desktop_native_menu_bar$'`
