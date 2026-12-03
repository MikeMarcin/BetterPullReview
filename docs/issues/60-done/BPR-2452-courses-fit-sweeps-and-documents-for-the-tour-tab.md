---
schema: "implement-rfc.card.v1"
id: "BPR-2452"
title: "Composed courses, fit sweeps and documents for the tab, the follower and the chats' pages; saved drafts and chats open as they were"
status: "Done"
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

## Evidence

Landed 2026-12-01 on the implementing lane, after merging main at
`f8bfe1cfe` (chat Expand/Restore, the unattachable-line warning, replies to
you).

- The composed drawer course's tour section is the tab's, the chats' and the
  follower's: `tour-invitation`, `tour-tab-empty`, `tour-chats-empty`,
  `tour-tab-drafting`, `-proposal`, `-proposal-editing`, `-reset-asked`,
  `-reset-done`, `-proposal-one-added`, `tour-tab`, `-stop-editing`,
  `-stop-remove-asked`, `tour-stop-chat-new`, `-answered`,
  `-answered-expanded`, `-answered-text-200`, `-queue`, `-suggestion`,
  `-suggestion-editing`, `-enhanced`, `tour-chats-list`,
  `tour-whole-chat-new`, `-answered`, `-revision`,
  `tour-tab-revision-text-on-stop`, `-text-editing-on-stop`,
  `-removal-on-stop`, `tour-tab-narrowest-window`, `tour-follower`,
  `tour-follower-next-stop` and `tour-stop-chat-head-moved`. Every state the
  Tour tab's writing and its chat column had has its replacement here.
- Every end-to-end course that wrote a tour now writes it as the pull
  request's author, in the tab: the composition, cold import, tour link,
  Home, publication (fourteen courses), writing, chat queue, ask menu,
  dependable session, local draft tour and local draft check courses.
- Documents: `docs/architecture/review-tours.md` (the tour's tab, what core
  decides, what the host does around the tab),
  `docs/ux/workbench-specification.md`, `src/adapters/qt/AGENTS.md`, the
  RFC's As built section. `docs/ux/ai-experience.md` says nothing of where
  a tour's chat stands and is unchanged.
- **AC1:** on the lane's final build, `application_composed_drawer_fit_scale_100`
  (99.41 s), `_scale_200` (111.99 s) and `_cocoa` (112.63 s) pass: each
  refuses a state not reached in order and any fault, so a pass is every
  state above reached with none.
- **AC2:** `qt_drawer_surfaces_fit_scale_100`, `_125` and `_200` pass.
- The lane's runs: every Qt adapter and core test after the merge, 479 of
  483, the four being `qt_workbench_window_scale_100/125/200` (this lane's
  own test, fixed and passing in the rerun of 31 tour-related Qt tests on
  the final build) and `qt_profiles_settings_panel`, which fails on main at
  `f8bfe1cfe` (the desktop's View menu does not list Expand Chat,
  [[BPR-2455]]); 41 of 41 tour-related end-to-end courses on the final
  build; the 198 core tests of the `core-only` preset.
- **AC3:** held by this build writing and reopening, not by a store an
  earlier build wrote: no store, schema or tour model code changed, a draft
  reopens equal to the one saved
  (`application_review_tour_composition_public_path`,
  `application_review_tour_others_draft_public_path`) and a tour's chats
  reopen with their turns (`application_native_agent_sessions`,
  `application_tour_chat_queue_*`).
- **AC4:** `python3 scripts/verify_documentation.py --root .` prints
  `DOCUMENTATION_OK`; `python3 tests/scripts/verify_documentation_tests.py`
  runs 88 tests, OK.
- [[BPR-2445]]'s AC2: the `core-only` preset builds and its
  `architecture_boundaries` passes; `architecture_boundaries` passes in the
  dev preset.
- Not delivered: a window reopened on the pull request does not bring the
  tour's tab back (RFC, How the tab is opened).
- For the coordinator at the merge:
  `application_review_round_trip_composition_contract` fails on main at
  `f8bfe1cfe` before this lane (its source inventory does not list
  `window_unattachable_comment.cpp`), so its production application digest
  could not be read here. This lane changes `window_tours.cpp`,
  `window_navigation.cpp`, `window_workbench.cpp`, `window_composition.hpp`,
  `local_draft_desktop.cpp` and `main.cpp` (tab and navigation intents on
  records the composition already holds; no grant, provider, transport,
  mutation or publication path changes; `github_application.cpp` is main's)
  and needs that digest resealed with them.
