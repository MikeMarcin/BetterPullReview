---
schema: "implement-rfc.card.v1"
id: "BPR-2505"
title: "A pull request opened in a window starts on Overview's Status, never on the drawer tab (the Agent) the last pull request was left on"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2505--BPR-2505--d47f331f744d.json","kind":"defect","found_by":"owner, 2026-12-04: \"When I open a new PR I would like it to always start at the status on overview. Right now it seems to go back to agent if I was on agent in the previous pr I was looking at.\"","related_cards":["BPR-1781","BPR-2458"],"related_rfcs":["RFC-BPR-0105","RFC-BPR-0085"],"acceptance":["AC1","AC2","AC3","AC4"]}
acceptance: []
---

# BPR-2505: A pull request opens on Overview's Status

## Why

The owner, 2026-12-04: "When I open a new PR I would like it to always start
at the status on overview. Right now it seems to go back to agent if I was on
agent in the previous pr I was looking at."

## Cause

A window shows one pull request at a time, and Overview's Status drawer
(RFC-BPR-0085; its Comments, Tour and Agent tabs are the tray's, lent while
Overview shows, [[BPR-1781]]) is one widget for the window's life. Opening a
pull request ran RFC-BPR-0105's reset (`workbench_window::begin_review_open`
then `reset_review_surface`), which put Review's tray back on Comments but
never touched Overview's drawer, so the drawer kept whichever tab the last
pull request was left on. Left on the Agent, the next pull request opened on
Overview with the Agent in front; and since leaving Overview with its Agent
tab open turns the tray to the Agent too (look report-keeps-v001), Review
followed it.

## Change

The core decides, Qt presents.

1. **Core.** `bpr/core/review_open_tabs.hpp`: `core::overview_drawer_tab`
   (moved from Qt, which keeps the name as an alias) and
   `core::decide_review_open_tabs()`: every pull request opened in a window
   starts on Overview's Status and the code's Comments.
2. **Qt.** `reset_review_surface` applies that decision through
   `workbench_window::open_drawers_on`: the tray turns by
   `request_drawer_tab` (the core's route, [[BPR-2458]]) and Overview's drawer
   by the new `overview_status_drawer::open_on`, which never expands a
   collapsed drawer (its width and state are the window's layout) and falls
   back to Status for a tab the drawer has not.

## The rule

- **A new pull request** opened in a window, from Home, the repositories
  tree, a link, Recent or a restored review (every path that calls
  `begin_review_open`), opens on
  Overview (the opening preference's default) with the Status tab in front,
  and the tray on Comments.
- **Back to a pull request seen earlier** in the same window (reopened from
  Home or a link) is an opening too: it starts on Status. RFC-BPR-0105 ("A
  review opens fresh", AC06) already fixed this for the tray: "This holds
  whether or not the window last showed the same pull request." No pull
  request ever takes another's tab.
- **While a pull request stays shown** (Home and back with Return, another
  mode, a refresh) its drawers stay where the reviewer left them. Each
  window keeps its own.
- **Deep links and commands** still go where they ask: they are applied after
  the opening's reset. A link to a comment reveals it in Review or Discuss
  (`advance_link_location`), a link to the conversation opens Overview's
  Comments, Ask agent (Command-I) opens the Agent, a file link opens Review on
  that file, and Resume returns to the saved file in Review.
- The opening modality is unchanged: the reviewer's preference (Overview by
  default; Review or last used if chosen), and a mode chosen while the pull
  request loads is kept ([[BPR-1599]]).

## Acceptance

- **AC1:** `core::decide_review_open_tabs` says Overview's Status and
  Comments, the same for every opening (`core_review_open_tabs`).
- **AC2:** `overview_status_drawer::open_on` turns the drawer from the Agent
  to Status, stays on Status for a hidden tab and leaves a collapsed drawer
  collapsed (`qt_drawer_parts_scale_*`).
- **AC3:** In the composed application, a pull request left with Overview's
  drawer on the Agent keeps it through Home and Return; the next opened from
  Home shows Overview's Status and the tray's Comments; Ask agent still opens
  the Agent; the first pull request opened again starts on Status; what a
  link to the conversation page does (`open_overview_tab(comments)`) still
  opens Comments
  (`application_dependable_session_public_path`, step 7).
- **AC4:** RFC-BPR-0105's AC06 and AC07 course still passes in the same run.
