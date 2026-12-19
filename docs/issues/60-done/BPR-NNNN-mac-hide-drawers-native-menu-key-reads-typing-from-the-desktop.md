---
schema: "implement-rfc.card.v1"
id: "BPR-NNNN"
title: "qt_hide_drawers_native_menu_key fails intermittently on macOS: a person's typing reaches the note"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac"]
metadata: {"kind":"defect","found_by":"Release 0.6.0 build 187 macOS qualification-release (fe26a7df0): 1 of 1 in the comprehensive run, 2 of 3 alone","related_cards":["BPR-1295","BPR-1304","BPR-2672","BPR-2688"]}
acceptance: [{"criterion":"AC1: the cause is named from a measurement on the failing build","outcome":"pass","revision":"f3f40c30d","evidence":{"kind":"command","detail":"macOS, qualification-release of origin/main c067a3693 (same code as build 187) plus a diagnostic printing the note. 20 solo runs: two failed with the note reading '.half a sentence' and ' half a sentence', toggles=0, drawers open, note focused, activation moves=0. Command-B never typed a 'b'. A temporary injection posting a '.' key-down through -[NSApplication postEvent:atStart:] before the key reproduced the same symptom (note unchanged=0, focus kept, no activation move). The injection was not committed."}},{"criterion":"AC2: a key-down the course did not send makes the attempt retry; the course's own Command-B is not counted","outcome":"pass","revision":"f3f40c30d","evidence":{"kind":"command","detail":"With the injection: 'foreign keys=1 ... note unchanged=0', then '1 key-down(s) the course did not send reached the window during the key', then 'foreign keys=0 ... note unchanged=1', passed. Without it: foreign keys=0 on every attempt. Under CPU load one real foreign key-down was caught and retried the same way."}},{"criterion":"AC3: the course passes repeatedly alone and under load","outcome":"pass","revision":"f3f40c30d","evidence":{"kind":"command","detail":"qualification-release, ctest -R '^qt_hide_drawers_native_menu_key$'. 25 consecutive solo runs passed, with 9 activation-move retries, while another project's native GUI tests ran on the same desktop. An earlier 30-run series passed 29: the one failure lost activation to that project's windows in all five attempts, a bound the change does not alter. Six runs passed under eight busy CPU spinners. application_profile_empty_desktop_native_menu_bar, the probe's other user, passed. clang-format 22.1.8 applied; verify_test_waits passed."}}]
---

# BPR-NNNN: qt_hide_drawers_native_menu_key reads a person's typing

## What is wrong

macOS Release build 187 (fe26a7df0) failed `qt_hide_drawers_native_menu_key`
1 of 1 in the comprehensive run and 2 of 3 alone:

```text
hide-drawers-native-menu: note focused: toggles=0 open=1 activation moves=0 note has focus=1
FAILED: with a note focused, Command-B on the native menu bar types nothing and the note keeps the keyboard
```

## Cause

The course, not the product. The failing check is the note's text. The
drawers stayed open, the native Hide Drawers item was disabled and the note
kept the keyboard. With the note's text printed, the failures read
`.half a sentence` and ` half a sentence`: a period or a space at the caret,
which `setPlainText` leaves at the start. They are never the `b` that
Command-B would type.

The course runs on the shared live desktop. Once it activates its window,
that window is key, and whatever a person types goes to it. The earlier fix
(20f0c5b91) retried an attempt when the window's activation moved. Typing
needs no activation move, so that guard missed it. The View menu additions
(BPR-2672) and BPR-2688 are not involved. Hide Drawers' key path is
unchanged and correct.

## Fix

`tests/end_to_end/native_main_menu_probe_mac.mm` gains
`begin_foreign_key_count` and `foreign_key_count`. They use an AppKit local
event monitor to count the key-downs the process takes from its event queue
that the probe did not send itself. The probe's own keys go straight to
`-[NSApplication sendEvent:]` with a flag set, so they never count.
`tests/end_to_end/hide_drawers_native_menu_key_tests.cpp` starts the count
before it resets the note on each attempt. An attempt that received a
foreign key-down is retried the same way as one whose activation moved,
within the same five-attempt bound. The full claim (nothing hidden, nothing
typed, the note keeps the keyboard) is checked on an attempt that had
neither. A `b` typed by the course's own key would still fail.

## Not changed

Two copies of the course run side by side take activation from each other
on every attempt and use up the five attempts. The course is registered
`RUN_SERIAL TRUE`, so that is outside its contract, and the bound is left
as it was.

## Evidence

See the acceptance entries. The scratch build tree was removed after the
runs.
