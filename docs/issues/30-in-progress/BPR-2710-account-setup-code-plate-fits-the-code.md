---
schema: "implement-rfc.card.v1"
id: "BPR-2710"
title: "The sign-in code's plate fits the code and its copy icon"
status: "In Progress"
rfcs: ["RFC-BPR-0032"]
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"reservation":"docs/issues/_reservations/BPR-2710--BPR-2710--66e6ba725801.json","origin":"owner chat 2027-01-01, with a screenshot of Connect your GitHub account, step 3 Sign in","related_cards":["BPR-2132","BPR-0773"],"acceptance":["AC1","AC2","AC3","AC4","AC5"]}
---

# BPR-2710: The sign-in code's plate fits the code and its copy icon

## The owner's words (2027-01-01)

"I dont like how far my eyes have to move to copy that code, and it can just
be an icon anyways, but make that box fit the control instead of the full
window width"

## What is wrong

In the account setup's Sign in step, browser way, the plate under "Enter this
code on GitHub's sign-in page:" spans the whole window. The code is at its left
edge and the **Copy code** button at its right, so in a wide window the button
is more than a thousand pixels from the code it copies.

## Scope

`account_setup_view::build_browser` in
`src/adapters/qt/src/account_setup_view.cpp`, its view test and the button
face course. The `gh auth login` plate, the expiry text, the other steps and
`device_authorization_panel` stay as they are.

## Acceptance

- AC1. At a narrow and a wide window width the plate is exactly as wide as the
  code, the copy control and its padding, and its left edge is the left edge
  of the text above it.
- AC2. The copy control is an icon-only button directly after the code, with
  the accessible name and tooltip "Copy code". It takes keyboard focus and
  shows a focus ring. Pressing it copies only the code.
- AC3. After a press the button briefly says "Copied". The plate, the code and
  the button keep their geometry meanwhile. A refreshed time left for the same
  code ends neither that feedback nor the button's keyboard focus.
- AC4. The icon and the button's hover, press and focus faces meet the
  profile's contrast floors on the plate in the built-in light, dark and
  high-contrast themes, and follow a palette change.
- AC5. The step is rendered offscreen in light and dark at a wide window and
  the renders are inspected.
