---
schema: "implement-rfc.card.v1"
id: "BPR-2696"
title: "qt_profiles_settings_panel fails because it still counts six commands in the desktop bar's Find"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"kind":"defect","found_by":"0.6.0 release qualification build, macOS arm64 (5 of 5 runs; the same failure is on origin/main 93bab3111)","related_cards":["BPR-2672","BPR-2669","BPR-2676","BPR-2687","BPR-1493","BPR-1304"],"related_rfcs":["RFC-BPR-0113","RFC-BPR-0077"]}
acceptance: [{"criterion":"AC1: qt_profiles_settings_panel passes on macOS, repeatedly","outcome":"pass","revision":"21221e176","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R profiles_settings (five runs)","detail":"Failed on origin/main 93bab3111 with 'Find, file and change navigation, First and Last change and Go to header/source lead it, on the window's keys'; passes 5 of 5 after the count is seven."}},{"criterion":"AC2: the keyboard shortcut catalogue courses still pass","outcome":"pass","revision":"21221e176","evidence":{"kind":"command","command":"ctest --test-dir build/dev -R 'keyboard|shortcut|profiles_settings'","detail":"4 of 4 pass: qt_keyboard_shortcuts_scale_100, _125, _200 and qt_profiles_settings_panel."}},{"criterion":"AC3: the format check and documentation gate pass","outcome":"pass","revision":"21221e176","evidence":{"kind":"command","command":"_coding-standard/scripts/format.py --check on the changed file; python3 scripts/verify_documentation.py --root .","detail":"format_check.py: Formatting check passed (clang-format 22.1.8). Documentation gate: the only error is this card's unallocated placeholder ID, so it is owed again after allocation."}}]
---

# BPR-2696: count Find and Replace in the desktop bar's Find

## What is wrong

[[BPR-2672]] (commit `adf713dd3`) added **Find and Replace** to View > Find,
after the pane's Find, Next and Previous, in the window's menu
(`workbench_window_queue_controls_and_menus.cpp`) and in the resident desktop
bar (`desktop_menu_bar.cpp`), with its catalogue row in
`keyboard_shortcuts.cpp`. Find now holds seven commands in both menus. The
product contract and the workbench specification's key table record it.

`tests/adapters_qt/profiles_settings_panel_tests.cpp` still asserted that the
desktop bar's Find holds six, so one compound check failed on every run:

```
FAILED: Find, file and change navigation, First and Last change and Go to header/source lead it, on the window's keys
```

The product is right and the test was stale. No other change to the
keyboard-shortcut table broke it: [[BPR-2669]] rewrote the Expand and Restore
chat rows' wording in place, and [[BPR-2676]] and [[BPR-2687]] each removed a
tour row; none changes View's count, order or keys.

## What changed

The test expects seven commands in Find and says why. The next check already
compares Find's titles, in order, with the window's own Find, so it covers
the new row's place. No product code changed.

## Evidence

| Claim | Command | Result | Commit |
|---|---|---|---|
| Red before the fix | `ctest --test-dir build/dev -R profiles_settings` on `origin/main` `93bab3111` | Failed: the check above | pre-existing |
| Green after, repeatedly | the same command, five runs | 5 of 5 pass | 21221e176 |
| The shortcut courses still pass | `ctest --test-dir build/dev -R 'keyboard\|shortcut\|profiles_settings'` | 4 of 4 pass | 21221e176 |
| Format and documentation gates | `_coding-standard/scripts/format_check.py` on the changed file; `python3 scripts/verify_documentation.py --root .` | Formatting check passed; the only documentation error is this card's placeholder ID (owed again after allocation) | 21221e176 |
