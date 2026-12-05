---
schema: "implement-rfc.card.v1"
id: "BPR-2512"
title: "A long pull request title leaves the mode switcher its names on a wide window"
status: "Done"
rfcs: []
depends_on: ["BPR-2197"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","origin":"owner report, 2026-12-05: \"I think we give long PR titles a little too much space and end up shrinking the mode labels to their compact form for a long PR title even on like a full screen window on a macbook pro.\"","related_cards":["BPR-0722","BPR-1129","BPR-2197"],"revision":"97455b449","frontend_design":"frontend-design:frontend-design loaded before the change; no new visual language, only the order in which the title row's items yield","reservation":"docs/issues/_reservations/BPR-2512--BPR-2512--ae232d19c2af.json"}
acceptance: [{"criterion":"AC1: at 1512 and 1728 points with a very long title, every mode shows its name and key and the title elides, whole in its tooltip","outcome":"pass","revision":"97455b449","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_workbench_title_row_scale_(100|125|200)$'","detail":"New test_a_long_title_leaves_the_modes_their_names, four modes and five (Author): at 1728 and 1512 the switcher is fold_face::names_keyed, every mode's button shows its name with no glyph, the name shows the repository, #214 and the title elided with an ellipsis, the elided title is at least 240 pixels, and the tooltip holds the whole title. Measured at 100%: four modes, switcher 383 px, name 910 px at 1728 and 696 px at 1512; five modes, switcher 471 px, name 823 px and 608 px. Before the change the names showed only when the whole title fit, so these widths drew icons with the open mode named."}},{"criterion":"AC2: a window genuinely too narrow for every name beside a readable title folds the switcher","outcome":"pass","revision":"97455b449","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_workbench_title_row_scale_(100|125|200)$'","detail":"At 1000 the same long title gives fold_face::open_named (four and five modes) and the name keeps #214. test_the_switcher_folds_to_glyphs still reaches every face; with the design's long title: names and keys at 1600 and 1366, names at 1280, open mode named at 1100 and 960 (it was names at 1600 and open mode named from 1366). No face returns at a narrower width (test_strip_identity_stays_at_every_width, pixel by pixel to the floor)."}},{"criterion":"AC3: the decision is one deterministic rule, tested on its own","outcome":"pass","revision":"97455b449","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_fold_faces$'","detail":"bpr::qt::switcher_face_fits (fold_faces.hpp) decides from the room and three widths: names (with or without keys) while the room holds min(whole name, repository and number plus the 240-pixel title share); the open mode named while it holds min(whole, repository and number plus the 80-pixel minimum); glyphs otherwise. fold_faces_tests: a long title keeps names and keys down to its share, then the open mode named, then glyphs; a short title keeps the names while it shows whole; a hidden name asks for nothing; no face returns at a narrower room over 1600 to -10."}},{"criterion":"AC4: gates","outcome":"pass","revision":"97455b449","evidence":{"kind":"command","command":"_coding-standard/scripts/format.py --dry-run <6 changed C++ files>; _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors --paths <changed units>; ctest --preset dev -R '^(qualification_case_inventory_contract|command_correctness_registry_contract|qt_workbench_window_scale_100|qt_local_draft_window)$'; python3 scripts/verify_documentation.py --root .","detail":"Format clean (clang-format 22.1.8); tidy passes on workbench_window_home_landing.cpp, workbench_window_queue_controls_and_menus.cpp and fold_faces_tests.cpp. Resealed tests/workbench_case_inventory.json source_sha256 and listed the new case under --title-row and the default run; the inventory counts move by one (267 occurrences, 136 default cases). application_review_round_trip_composition_contract digests only src/app sources, which this change does not touch."}}]
---

# BPR-2512: A long pull request title leaves the mode switcher its names on a wide window

## Observed

The owner, 2026-12-05, on macOS: a long pull request title shrinks the mode
labels to their compact form even in a full-screen window on a MacBook Pro
(1512 or 1728 points wide).

## Cause

[[BPR-2197]] gave the title row one fold for the mode switcher, widest face
first: names and keys, names, icons with the open mode named, icons alone.
A face with every name fit only when the **whole** name fit beside it:
repository, number and every word of the title
(`apply_strip_width` in `workbench_window_queue_controls_and_menus.cpp`,
`room >= whole`). A title of a hundred-odd characters is wider than any
laptop window leaves, so the switcher always dropped to icons with the open
mode named, however wide the window was. The title won the space.

## Change

- **The rule.** `bpr::qt::switcher_face_fits` (`fold_faces.hpp`) decides
  from the room and three widths (`switcher_name_widths`): every mode's
  name, with or without its key, shows while the room holds the whole name
  or the repository and number with a 240-pixel title
  (`identity_title_share`), whichever is less. The open mode alone keeps its
  name while the room holds the row's 80-pixel minimum title
  (`identity_title_minimum`, unchanged). The glyphs always fit.
- **The title** takes what the modes leave and elides at its end
  (`update_strip_identity`, unchanged); the whole name stays in the label's
  tooltip.
- `strip_identity_whole_width` and `strip_identity_titled_width` become one
  `strip_identity_name_widths`.
- Presentation only: the switcher's faces are measured Qt layout, so the
  rule stays in the Qt adapter beside the shared fold; it is a pure function
  of its inputs.

## Verification

macOS arm64, Debug, dev preset, offscreen. Revision `97455b449`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `qt_workbench_title_row_scale_{100,125,200}` > `test_a_long_title_leaves_the_modes_their_names` | pass |
| AC2 | same suites: 1000 folds; `test_the_switcher_folds_to_glyphs` and `test_strip_identity_stays_at_every_width` updated to the new priority | pass |
| AC3 | `qt_fold_faces` > `test_a_long_title_leaves_the_modes_their_names` | pass |
| AC4 | format, tidy on changed units, inventory contracts, `qt_workbench_window_scale_100`, documentation gate | pass |

## Limits

- The 240-pixel share is a judgement, not a measurement the owner chose:
  about 35 characters of the title at the default font. A look at a frozen
  build is the owner's to ask for.
- `ctest --preset dev` was not run whole, nor `coding-tidy` over the
  tree: the machine's disk was full for much of the round. Tidy ran on the
  changed units; `qt_local_draft_window` (whose local-draft name widths now
  go through the same function) passes.
