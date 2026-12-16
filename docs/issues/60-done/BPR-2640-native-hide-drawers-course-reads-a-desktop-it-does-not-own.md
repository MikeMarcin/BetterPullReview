---
schema: "implement-rfc.card.v1"
id: "BPR-2640"
title: "qt_hide_drawers_native_menu_key fails when the shared desktop takes its window's keyboard during Command-B"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2640--BPR-2640--42c549a894d2.json","found_by":"0.6.0 release build 168, macOS qualification-release (AppleClang -O3, comprehensive), source f79cfcad1, 5/5 reruns","related_cards":["BPR-1295","BPR-1304"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"2247425fc","evidence":{"kind":"command","detail":"Root cause reproduced on the unchanged build 168 binary and on dev: with a second native course started 0.3-0.5 s after it, the course failed with the build 168 message (toggles=0 open=1). The note read \"Claude Code's `WorktreeCreate` hookhalf a sentence\" and \" half a sentence\": live typing from the shared desktop, with the window's activation gone. The Hide Drawers item was disabled and no toggle was dispatched, so the product held."}},{"criterion":"AC2","outcome":"pass","revision":"2247425fc","evidence":{"kind":"command","detail":"Fixed course: in a contention run against the build 168 binary at 0.2-1.4 s offsets, every run passed, re-sending once where the activation moved. ctest --preset dev -R hide_drawers: qt_hide_drawers_native_menu_key passed. Also passing: coding-format-check, and clang-tidy (warnings as errors) on the changed file."}}]
---

# BPR-2640: the native Hide Drawers course reads a desktop it does not own

## What is wrong

`qt_hide_drawers_native_menu_key` ([[BPR-1295]]) runs in the owner's Aqua
session. The course's window takes the keyboard on that shared desktop. In
build 168 it failed "with a note focused, Command-B on the native menu bar
hides nothing and types nothing" five times out of five, with toggles=0 and
the drawers open. The disabled native item and the editor's
`ShortcutOverride` claim held. The course's other two readings did not:

- Another process's window took activation, and Qt cleared the note's focus
  with it.
- A person typing elsewhere typed into the note while the course's window
  had the keyboard.

Both reproduce by starting a second native course alongside this one. No
product change from BPR-2629, BPR-2632, BPR-2633, BPR-2634 or f224c6459 is
involved. The release binary passes alone, in and out of the network
sandbox.

## Fix

The course counts `focusWindowChanged` across each attempt. An attempt
during which the window's activation moved, or no key window took the key,
proves nothing about the note's focus or text. When that happens the course
resets the note, activates the window again and sends the key again, up to
five times. Every attempt still checks that the key hid no drawer. The
attempt the window kept still checks the full claim: nothing hidden, nothing
typed, and the note keeps the keyboard. The list half also re-sends a key
lost with the keyboard. A toggle counts only once it is dispatched. Product
code is unchanged.
