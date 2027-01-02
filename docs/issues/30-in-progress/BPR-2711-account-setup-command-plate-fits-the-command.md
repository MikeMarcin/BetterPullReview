---
schema: "implement-rfc.card.v1"
id: "BPR-2711"
title: "The gh auth login plate fits the command and its copy icon"
status: "In Progress"
rfcs: ["RFC-BPR-0032"]
depends_on: ["BPR-2710"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"reservation":"docs/issues/_reservations/BPR-2711--BPR-2711--ccb8792237c6.json","origin":"owner chat 2027-01-01, the follow-up question to BPR-2710","related_cards":["BPR-2710"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6"]}
---

# BPR-2711: The gh auth login plate fits the command and its copy icon

## The owner's words (2027-01-01)

Of the sign-in code's plate, which [[BPR-2710]] changed: "I dont like how far
my eyes have to move to copy that code, and it can just be an icon anyways,
but make that box fit the control instead of the full window width".

Asked whether the `gh auth login` box, which still spans the full width with
Copy at the far right, should match: "Yes".

## What is wrong

In the account setup's Sign in step, GitHub CLI way, a signed-out gh shows
`gh auth login` on a plate that spans the whole window. The command is at its
left edge and the **Copy** button at its right.

## Scope

`account_setup_view::build_github_cli` in
`src/adapters/qt/src/account_setup_view.cpp`, with one shared implementation of
both plates' copy buttons, its view test and the button face course. The
sign-in code's plate looks and behaves as [[BPR-2710]] left it; everything else
on the page stays as it is.

## Acceptance

- AC1. At a narrow and a wide window width the plate is exactly as wide as the
  command, the copy control and its padding, and its left edge is the left edge
  of the line above it, which says gh is signed out.
- AC2. The copy control is an icon-only button directly after the command, with
  the accessible name and tooltip "Copy command". It takes keyboard focus and
  shows a focus ring. Pressing it copies only `gh auth login`.
- AC3. After a press the button says "Copied" for 1.6 seconds, as a tick, in a
  bubble and in a polite announcement. The plate, the command and the button
  keep their geometry meanwhile and after.
- AC4. The icon and the button's hover, press and focus faces meet the
  profile's contrast floors on the plate in the built-in light, dark and
  high-contrast themes, and follow a palette change.
- AC5. Both plates' copy buttons come from one implementation, and the sign-in
  code's checks from [[BPR-2710]] still pass.
- AC6. The signed-out state is rendered offscreen in light and dark at a wide
  window, with the "Copied" state, and the renders are inspected.
