---
schema: "implement-rfc.card.v1"
id: "BPR-1271"
title: "Redesign the menu-bar Dif template image"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"origin":"Owner note on attended item BPR-1250-help-v003, session f18e0aba4e53e518cd4f57a4dbcfc475, event 8, decision a2b6a4dd-6865-4c03-bc4b-c87b3f5c2012, 2026-10-04T04:12:30Z","reservation":"docs/issues/_reservations/BPR-1271--BPR-1271--c1d270d5fab0.json","related_rfcs":["RFC-BPR-0031"],"related_cards":["BPR-1250","BPR-0766","BPR-0767"]}
acceptance: [{"criterion":"The owner accepts the new glyph as seen in the menu bar of a frozen build","outcome":"pass","revision":"ef655444fa59391bbe2fef6b1a22eb6a92b4ac8c","evidence":{"kind":"artifact","detail":"Owner in chat, 2026-12-08: \"Menu bar looks good go with the eyes version\" (the shipped glyph with eye dots, not the plain-patch alternative). Frozen root /Users/jaeger/bpr-1271-menubar-dif-v002.h8kynb4r, executable sha256 9245e6a6ee88547306b20f1c0ebec8f53197b43c033778c51be54af9d4b5445c, launcher --check passed; "}},{"criterion":"dif_status_item_template_contract, qt_menu_bar_status_item and qt_menu_bar_status_item_cocoa pass on the new pair","outcome":"pass","revision":"7da4c4c6a6cdfd116d1bb0b3860603fba8ec7bdd","evidence":{"kind":"command","detail":"ctest --preset dev -R the three tests: passed (worktree build/dev, Aqua console session)."}},{"criterion":"application_profile_empty_desktop_native_menu_bar still passes in an Aqua session","outcome":"pending","revision":"7da4c4c6a6cdfd116d1bb0b3860603fba8ec7bdd","evidence":{"kind":"command","detail":"Carried by BPR-2585 (the course fix landed in 90c06039b; its Aqua run is parked there). Status-item checks pass; the course fails on 'every declared Pull Request command is offered in order with no window open', identically with main's template pair rebuilt into the same tree, so the failure predates this card and needs its own fix."}}]
---

# BPR-1271: Redesign the menu-bar Dif template image

## Origin

The owner accepted [[BPR-1250]]'s windowless menu bar (the app stays running
with Dif in the menu bar and Help in the windowless menus) and added, verbatim:

> It works, I'm not sure why but dif doesn't look great to me once it's actually there in the menu bar.

Source: session `f18e0aba4e53e518cd4f57a4dbcfc475` (state
`/Users/jaeger/.mask/attended-review/owner-review-20261003-recent-v001`),
candidate `BPR-1250-help-v003` (fingerprint `51ea8a00…725895`, frozen build of
`4c8bcda0b` in `/Users/jaeger/bpr1250-review-v003.pDiQ9g`, executable sha256
`bf212edf…4b82a5`), event 8, decision
`a2b6a4dd-6865-4c03-bc4b-c87b3f5c2012`. The decision carries a screenshot of
the owner's dark menu bar with Dif at the left of the status items. It stays
in the session's event log and is not committed, because it shows other
applications' items.

The Accept stands on BPR-1250. Its criterion "the status item is a monochrome
Dif template image macOS tints" passed at `BPR-1250-menubar-dif-v001` and is
not reopened. This card carries only the look.

## Current state

- `scripts/dif_status_item_template.py` is the only maker of the image. It
  reads the accepted neutral master
  (`src/adapters/qt/assets/dif/source/dif-neutral-master.png`, sha256 pinned
  in the script), keeps the head down to the neck, inks the dark fur (ears,
  eye patches, eyes, nose and mouth) plus a one-point outline, and
  box-averages it to 18 x 18 and 36 x 36.
- The frozen render is the committed pair
  `src/adapters/qt/assets/status-item/dif-template.png` and
  `dif-template@2x.png`. `dif_status_item_template_contract` holds them
  byte-exact to the script, so a new look is a new recipe plus a deliberate
  `generate`, not a hand edit.
- `qt::menu_bar_status_icon` loads the pair with `setIsMask(true)`, and
  `qt_menu_bar_status_item(_cocoa)` checks mask, size and black-with-alpha.
- As drawn, the pale face is transparent, so on the bar it is the bar's own
  colour inside the outline. The eye patches and ears are the largest inked
  areas at 18 points.

## Outcome

A menu-bar glyph the owner judges reads well as Dif in the real menu bar, in
light, dark and highlighted bars, still a template image that macOS tints.

## Suggested approach

Run a design iteration with `frontend-design` or the
`sprite-sheet-animation-updater` skill. Compare candidate silhouettes at 16,
18, 20 and 22 points, at 1x and 2x, on light, dark and highlighted bars,
beside typical system status items. Candidates could include the head without
the outline, filled rather than hollow face shapes, fewer interior details, or
a simplified mark derived from Dif. Keep the result a reproducible recipe in
`scripts/dif_status_item_template.py`, the master's provenance and the
contract test. Ask the owner one Accept/Reject question on a frozen build
showing the chosen glyph in the menu bar, with the alternatives as media.

## Direct acceptance

- The owner accepts the new glyph as seen in the menu bar of a frozen build.
- `dif_status_item_template_contract`, `qt_menu_bar_status_item` and
  `qt_menu_bar_status_item_cocoa` pass on the new pair.
- `application_profile_empty_desktop_native_menu_bar` still passes in an
  Aqua session.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. `scripts/dif_status_item_template.py` is unchanged since the owner's 2026-10-03 remark; no redesign has been made.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Redesign 2026-12-08

Design pass made with the `frontend-design` skill. Candidates were rendered from
the accepted master offscreen at 18 and 36 pixels on light, dark and highlighted
bars: the current hollow head, a crisper hollow head, features only (ears,
patches, nose, no outline), a solid head with seams, and a solid head with the
patches as holes, with and without eye dots and with a rounded chin.

The diagnosis: the hollow head inks the patches and ears and leaves the face
transparent, so on a dark bar the face is the bar's dark and the patches are the
light tint. That is Dif's negative, which is likely why it "doesn't look great"
on the owner's dark bar. The chosen recipe, at `7da4c4c6a`, draws the head
solid, leaves the eye patches and nose as holes with solid eye dots inside,
separates each ear from the face with a three-quarter-point seam, and rounds the
chin the neck cut left flat. On a dark bar the face is light and the patches
dark, as Dif is. It stays 18 x 18 and 36 x 36: the canvas divides only those
sizes exactly, and the C++ checks hold the size. The mouth is dropped because
it cannot be drawn at 18 points.

| Check | Result |
|---|---|
| `python3 scripts/dif_status_item_template.py check` | `STATUS_ITEM_TEMPLATE_OK: check` |
| `ctest --preset dev -R '^(dif_status_item_template_contract\|qt_menu_bar_status_item(_cocoa)?\|application_profile_empty_desktop_native_menu_bar)$'` | the first three pass. The empty-desktop course passes its status-item checks (the item is visible, a mask, and the only one AppKit has) and fails one unrelated check, "every declared Pull Request command is offered in order with no window open". It fails identically with main's template pair rebuilt into the same tree, so it predates this card |

The new contract control `test_control_a_head_without_its_five_features_is_refused`
refuses a dark mask without five pieces or with a misplaced nose.

Attended candidate (not opened by the implementer): frozen root
`/Users/jaeger/bpr-1271-menubar-dif-v001._b3jt1ep`, `FROZEN_COMMIT`
`7da4c4c6a6cdfd116d1bb0b3860603fba8ec7bdd`, executable sha256
`8f941b49…a1b239a`, launch `python3 /Users/jaeger/bpr-1271-menubar-dif-v001._b3jt1ep/launch.py`
(fixture `check-failure-v1`, fixture agent only, `--check` passed). Media:
`/Users/jaeger/bpr-1271-menubar-dif-v001._b3jt1ep/bpr-1271-glyph-comparison.png`
shows main's glyph, the chosen glyph and the plain-patch alternative at 2x and
1x on the three bars. Question: "Does Dif now read well in your menu bar
(light, dark and highlighted)? Accept, or Reject with what to change."

## Centring 2026-12-08

The owner said the comparison sheet showed none of the glyphs centred. The
sheet was at fault: its tiles put each glyph about 35 pixels from the left and
68 from the right. The committed pair was centred left to right (@2x 1 and 1
empty columns, 1x 0 and 0) but the @2x sat one pixel high (5 empty rows above,
6 below; the 1x has 2 and 3). At `ef655444f` the recipe lowers the @2x one
whole pixel at render time (`LOWERED_PIXELS`), leaving 6 above and 5 below;
the 1x is unchanged, since lowering a whole point there gives 3 and 2 with a
fainter top row. The glyph's ink is 25 rows tall at @2x, so no whole-pixel
placement is exactly centred in the 48-pixel-tall item: one side always has
the extra pixel. `dif_status_item_template_tests.py` now checks the @2x ink is
centred within one pixel on both axes, with a control for the measurement.

| Check | Result |
|---|---|
| `python3 scripts/dif_status_item_template.py check` | `STATUS_ITEM_TEMPLATE_OK: check` (the 1x bytes unchanged) |
| `python3 tests/scripts/dif_status_item_template_tests.py` | 9 tests OK |

The Qt checks (`qt_menu_bar_status_item(_cocoa)`) hold size, mask and
black-with-alpha, which a one-pixel move does not change; they were not re-run.

The comparison sheet was redrawn to place each image as AppKit does: Qt's
`QSystemTrayIcon` asks for a square status item, 22 points wide, and the
18-point image sits 2 points from each side and 3 above and below in a
24-point bar. Every tile, large and small, uses that placement, with red ticks
at the item's centre lines. It shows main's glyph, the lowered glyph and the
plain-patch alternative at the new placement, at @2x and 1x, on light, dark
and highlighted bars.

The old root `/Users/jaeger/bpr-1271-menubar-dif-v001._b3jt1ep` was removed
with `scripts/freeze_attended_build.py remove`.

Attended candidate (not opened by the implementer): frozen root
`/Users/jaeger/bpr-1271-menubar-dif-v002.h8kynb4r`, `FROZEN_COMMIT`
`ef655444fa59391bbe2fef6b1a22eb6a92b4ac8c`, executable sha256
`9245e6a6…4b5445c`, launch
`python3 /Users/jaeger/bpr-1271-menubar-dif-v002.h8kynb4r/launch.py` (fixture
`check-failure-v1`, opened on the pull request, fixture agent only, `--check`
passed). Session line: `SESSION_LINE:Frozen from ef655444fa59 “BPR-1271: lower
the @2x menu bar Dif one pixel so it sits centred” (2026-12-08T09:20:39-08:00),
HEAD of worktree-agent-abe704bba09efb529 at freeze.` Media:
`/Users/jaeger/bpr-1271-menubar-dif-v002.h8kynb4r/bpr-1271-glyph-comparison.png`
(sha256 `6eb22288…e67b50de`; its renderer is
`/Users/jaeger/bpr-1271-menubar-dif-v002.h8kynb4r/bpr-1271-centred-sheet.py`).
Question: "Does Dif, lowered one pixel (the middle row of the sheet, and the
menu bar of this build), sit centred and read well in light, dark and
highlighted bars? Accept, or Reject with what to change."
