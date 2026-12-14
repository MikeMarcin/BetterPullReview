---
schema: "implement-rfc.card.v1"
id: "BPR-2585"
title: "Empty-desktop native menu bar course passes in an Aqua session"
status: "Parked"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2585--BPR-2585--17eb54a1701f.json","origin":"found while checking BPR-1271 on 2026-12-08","milestone_plan":{"id":"bpr-2585-empty-desktop-menu","path":"docs/rfcs/plans/bpr-2585-empty-desktop-menu/milestone-plan.json"}}
parked_on: "human-review"
---

# BPR-2585: Empty-desktop native menu bar course passes in an Aqua session

## Initial finding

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


## Recheck on 2026-12-13

The new manual choice from `24c1749d6` broke the earlier two-command
assumption. The offscreen test printed the window and resident menus.
Only the window carried Address Feedback Without an Agent. At `648bc8a10`
the resident menu declares it in the same position, disabled and hidden
alongside Address Feedback and draft state. Both checks now name all three
hidden actions. The offscreen test compares order and shortcuts and tries
every command with no window. It also caught the old shortcut indices
after the menu gained its new action.

`qt_profiles_settings_panel`, `application_profile_management_public_path`,
`application_address_feedback_public_path` and `test_waits_contract` passed
on macOS dev. The native course built and is registered once. Its SHA-256
is `e0d1a10382e91c3620adb5819ba631d7786080f5497b0d380674cba8ef8bea98`.
The wizard `c58c18bb-f889-4e39-b989-434ec13c47b5`
at `/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/aqua/state`
is active. It checks this executable before running the native course
and saves the test log for inspection. The owner runs it in a private
Aqua session because it drives the Dock. No native pass is claimed.
