---
schema: "implement-rfc.card.v1"
id: "BPR-2710"
title: "The sign-in code's plate fits the code and its copy icon"
status: "Done"
rfcs: ["RFC-BPR-0032"]
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"reservation":"docs/issues/_reservations/BPR-2710--BPR-2710--66e6ba725801.json","origin":"owner chat 2027-01-01, with a screenshot of Connect your GitHub account, step 3 Sign in","related_cards":["BPR-2132","BPR-0773"],"acceptance":["AC1","AC2","AC3","AC4","AC5"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"22a7597b0bdc4a0e5212a94ee161cf6abed6af3e","evidence":{"kind":"command","detail":"ctest --preset dev -R qt_account_setup_view: passed (macOS, offscreen). check_code_plate at window widths 480 and 1840: the plate's width equals the code's hint, the button, the spacing and the margins, and its left edge equals the address line's. Against the previous source the same test reported the plate's width and the button's place wrong at both widths."}},{"criterion":"AC2","outcome":"pass","revision":"22a7597b0bdc4a0e5212a94ee161cf6abed6af3e","evidence":{"kind":"command","detail":"ctest --preset dev -R qt_account_setup_view: passed (macOS, offscreen). The button has an icon and no text, accessible name and tooltip Copy code, sits directly after the code, takes Tab focus, and Space copies exactly the code. qt_button_faces and qt_button_faces_cocoa measured its keyboard-focus face. application_account_setup_public_path and application_device_flow_cli_choice passed."}},{"criterion":"AC3","outcome":"pass","revision":"22a7597b0bdc4a0e5212a94ee161cf6abed6af3e","evidence":{"kind":"command","detail":"ctest --preset dev -R qt_account_setup_view: passed (macOS, offscreen). After a press the tooltip and its bubble say Copied and the icon changes; the plate, code and button geometry are unchanged then and after it reverts. A refreshed time left for the same code kept the same button, its focus and Copied."}},{"criterion":"AC4","outcome":"pass","revision":"22a7597b0bdc4a0e5212a94ee161cf6abed6af3e","evidence":{"kind":"command","detail":"qt_button_faces and qt_button_faces_cocoa passed with accountSetupCopyCode required in light, dark and both high-contrast themes, under Fusion and the macOS style in both system appearances. The view render course switched the shown step from a light to a dark palette and the icon and plate followed."}},{"criterion":"AC5","outcome":"pass","revision":"22a7597b0bdc4a0e5212a94ee161cf6abed6af3e","evidence":{"kind":"observation","detail":"Rendered step 3 offscreen at 1840 by 1100 in light and dark, and at 900 wide in the macOS style, and opened the PNGs: the copy icon sits right after the code on a plate that ends just past it, legible in both. The Copied state was also rendered in light: a tick in the button and the word below it. Renders are not committed."}}]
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
