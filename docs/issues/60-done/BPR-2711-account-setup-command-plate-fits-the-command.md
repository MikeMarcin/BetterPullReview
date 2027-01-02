---
schema: "implement-rfc.card.v1"
id: "BPR-2711"
title: "The gh auth login plate fits the command and its copy icon"
status: "Done"
rfcs: ["RFC-BPR-0032"]
depends_on: ["BPR-2710"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"reservation":"docs/issues/_reservations/BPR-2711--BPR-2711--ccb8792237c6.json","origin":"owner chat 2027-01-01, the follow-up question to BPR-2710","related_cards":["BPR-2710"],"acceptance":["AC1","AC2","AC3","AC4","AC5","AC6"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"28327fe7fed3513f1832bae1d4976743ab85ae25","evidence":{"kind":"command","detail":"ctest --preset dev -R qt_account_setup_view: passed (macOS, offscreen). check_copy_plate at window widths 480 and 1840: the plate's width equals the command's hint, the button, the spacing and the margins, and its left edge equals that of the line saying gh is signed out. Against the previous source the same test reported the plate's width and the button's place wrong at both widths."}},{"criterion":"AC2","outcome":"pass","revision":"28327fe7fed3513f1832bae1d4976743ab85ae25","evidence":{"kind":"command","detail":"ctest --preset dev -R qt_account_setup_view: passed (macOS, offscreen). The button has an icon and no text, accessible name and tooltip Copy command, sits directly after the command, takes focus, and Space copies exactly gh auth login. qt_button_faces and qt_button_faces_cocoa measured its keyboard-focus face. application_account_setup_public_path and application_device_flow_cli_choice passed."}},{"criterion":"AC3","outcome":"pass","revision":"28327fe7fed3513f1832bae1d4976743ab85ae25","evidence":{"kind":"command","detail":"ctest --preset dev -R qt_account_setup_view: passed (macOS, offscreen). After a press the tooltip and its bubble say Copied, the icon changes and one polite announcement says Copied; the plate, command and button geometry are unchanged then and after it reverts. The 1.6 second interval is the one the sign-in code uses."}},{"criterion":"AC4","outcome":"pass","revision":"28327fe7fed3513f1832bae1d4976743ab85ae25","evidence":{"kind":"command","detail":"qt_button_faces and qt_button_faces_cocoa passed with accountSetupCopyCommand required in light, dark and both high-contrast themes, under Fusion and the macOS style. The view render course switched the shown step from a light to a dark palette and the icon and plate followed."}},{"criterion":"AC5","outcome":"pass","revision":"28327fe7fed3513f1832bae1d4976743ab85ae25","evidence":{"kind":"command","detail":"ctest --preset dev -R qt_account_setup_view: passed (macOS, offscreen). add_copy_tool in account_setup_view.cpp builds both plates' copy buttons. The sign-in code's checks from BPR-2710 passed, including Copied and focus kept through a refreshed time left."}},{"criterion":"AC6","outcome":"pass","revision":"28327fe7fed3513f1832bae1d4976743ab85ae25","evidence":{"kind":"observation","detail":"Rendered the signed-out gh step offscreen at 1840 by 1100 in light and dark, at rest, with keyboard focus and saying Copied, and opened the PNGs: the copy icon sits right after the command on a plate that ends just past it, legible in both. Copied is a tick in the button and the word below it. Renders are not committed."}}]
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
