---
schema: "implement-rfc.card.v1"
id: "BPR-2662"
title: "Open on GitHub from a babysat line's menu on Home"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2662--BPR-2662--5c0284d00702.json","found_by":"owner, 2026-12-17: \"I should be able to go to the GitHub pr page from a babysitted context menu on home.\"","related_cards":["BPR-2557","BPR-2567","BPR-1338"],"related_rfcs":["RFC-BPR-0138","RFC-BPR-0144"]}
acceptance: []
---

# BPR-2662: Open on GitHub from a babysat line's menu on Home

## What the owner asked

2026-12-17:

> I should be able to go to the GitHub pr page from a babysitted context menu
> on home.

## What was there

Home's own row menu (`HomeRowMenu`, a queue row or a Recently viewed row,
babysat or not) already holds the window's Open on GitHub ([[BPR-1338]]).
The Babysitting section's line menu (`homeBabysatLineMenu`) held Babysitting
Status, Show in Home, Babysitting Options…, Babysitting Log and Stop
Babysitting, and no way to the pull request's page; the line's title opens
the review, not the page.

## Change

- The line's menu gets **Open on GitHub**, worded as a Home row's, right
  after Show in Home. It is offered on every line, an ended one too, whose
  pull request is still on GitHub.
- It names the line's `core::pull_request_ref` through a new
  `home_babysitting_section::set_page_dispatch`; the window wires it to its
  existing `open_pull_request_page`, which the babysitting status's Open on
  GitHub button already uses. The host admits the ref as a Home queue row's
  (`core::admit_queue_pull_request_page`) and opens it in the window's
  browser; Qt builds no address.
- RFC-BPR-0138's line-menu paragraph records the amendment.

No core decision changed: the line menu's offers were and stay a projection
of the line's `Ended` and its dispatches; whether a page may open is the
host's admission, already covered.

## Acceptance

- **AC1** The babysat line's menu offers Open on GitHub after Show in Home,
  on a babysat and an ended line, disabled with no page dispatch, and names
  the line's pull request (`qt_babysitting_status_widgets`).
- **AC2** Through the real composition, Open on GitHub on a babysat line
  opens `https://github.com/octo-org/review-repository/pull/4032` in the
  recording browser (`application_babysitting_public_path`).
- **AC3** Format, tidy and the documentation gate pass.
