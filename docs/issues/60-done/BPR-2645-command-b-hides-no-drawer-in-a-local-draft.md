---
schema: "implement-rfc.card.v1"
id: "BPR-2645"
title: "Command-B hides and shows no drawer in a local draft, in any mode, with Feedback's report in front or not"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2642--BPR-2645--55179efdc083.json","found_by":"owner, 2026-12-15, attended look at a frozen tests-on build of main 12c19ba46 (Author mode, local draft, Feedback report tab in front): \"it seems like cmd+b is completely broken for hiding and showing drawers.\"","related_cards":["BPR-1295","BPR-2632","BPR-2634","BPR-2639","BPR-2640"],"related_rfcs":["RFC-BPR-0122"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"f026b3fbd","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_hide_drawers_every_mode$'","detail":"Before the fix (main's command() restored as a negative control) the course fails with 'local draft in Author with the comparison in front: Hide Drawers is offered (Open a pull request to hide and show its drawers.)'; the pull request cases pass on both. With the fix it prints hide-drawers-every-mode:pass: on the real core, a pull request in Review and in Author, with the code in front, an agent's report in front with the keyboard in it, and the report with the keyboard in its chats; a local draft opened after the pull request was read in Overview, in Author and in Review, with the comparison in front, Feedback's report just opened from Open Feedback Report, with the keyboard in the report and in the drawer beside it. Each time Command-B hides every drawer, the command then offers Show, and Command-B shows exactly the drawers that were open; a drawer that held the keyboard hands it to the page in front. The draft's Overview disables the command with 'Overview keeps every drawer closed'."}},{"criterion":"AC2","outcome":"pass","revision":"f026b3fbd","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_workbench_window_scale_100|qt_keyboard_shortcuts_scale_100|qt_local_draft_window|qt_drawer_surfaces_fit_scale_100|qt_drawer_tabs_scale_100|qt_chat_expansion_scale_100|application_local_draft_desktop_public_path|application_feedback_evaluation_desktop_public_path)$'","detail":"All eight pass: the BPR-1295 Hide Drawers course of the workbench window, the shortcut catalogue, the local draft window, the drawer fit course through Author's Feedback report, and the composed local draft and feedback courses through the application's own window."}},{"criterion":"AC3","outcome":"pass","revision":"f026b3fbd","evidence":{"kind":"command","command":"cmake --build --preset dev --target coding-format-check && python3 _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors --paths <the three changed sources and the new test> && python3 scripts/verify_documentation.py --root .","detail":"clang-format 22.1.8 passes on 2799 files, clang-tidy passes with warnings as errors, and the documentation gate passes."}}]
---

# BPR-2645: Command-B hides and shows no drawer in a local draft

## What was wrong

The owner, on a frozen tests-on build of main 12c19ba46, in Author on a
local draft with Feedback's report in front: "it seems like cmd+b is
completely broken for hiding and showing drawers."

Hide Drawers ([[BPR-1295]]) is the core's command. A local draft's drawers
are the window's own: `workbench_window::command()` answers for them while a
draft shows, and its list of the draft's commands named Files and Comments
but not Hide Drawers. So in a local draft, in every mode, the command was
disabled with "Open a pull request to hide and show its drawers." and
Command-B, the View menu and the strip's button did nothing. Feedback's
report is only shown on a local draft ([[BPR-2634]]), so with it in front
the key never worked.

A second defect sat beside it. Entering Author asked the core to open Files
and Comments. A draft opened from a pull request read in Overview (Address
feedback, [[BPR-2632]]) left the core in Overview, which refuses to open a
drawer, so Author could open with both drawers closed and no key to open
them.

Not the cause: no editor or report page claims Command-B, the shortcut's
context is the window's, and a pull request's Review and Author, with an
agent's report in front or not, hid and showed the drawers as before.

## Change

- `command()` offers Hide Drawers in a local draft. Its Overview, which
  shows no drawer, disables it with Overview's own reason.
- In a local draft `dispatch_drawers_toggle` runs the core's own
  `toggle_workbench_drawers_intent` transition on the draft's drawers and
  what it last hid (`local_drawers_state`, `LocalHiddenDrawers`). The window
  keeps what the core decided, so hide and show restore exactly the drawers
  that were open, as in a pull request. A drawer opened or closed by hand
  drops the memory, as the core does. The tooltip names what Show brings
  back from the same state.
- Entering Author on a local draft opens Files and Comments in the window,
  not through the core.
- A drawer that held the keyboard and is hidden hands it to the report's
  page in front, an agent's or Feedback's, where it used to go to the
  hidden code.

## Tests

`tests/adapters_qt/hide_drawers_every_mode_tests.cpp`, ctest
`qt_hide_drawers_every_mode`: the window on the real core, keys delivered
through the window system, in Review and Author of a pull request and of a
local draft, with the code, an agent's report and Feedback's report in
front, and the keyboard in the page and in the drawer beside it.

## Beside BPR-2640

[[BPR-2640]] made the native course `qt_hide_drawers_native_menu_key` read
only a key its own window kept on a shared desktop; it changed that course,
not the product. This card changes the product and touches neither that
course nor the editor yield and native-menu disabling it checks: a pull
request's path is unchanged, and the course's pull request window takes the
same code. That course runs under Cocoa and takes the keyboard on the
desktop, so it was not run here (AGENTS.md: the owner's desktop is shared).

## Owner verdict

Attended session `29993bc4f280f1f875d47937854b3b35`, 2026-12-16. The owner
accepted all seven of its candidates.

| Candidate | Outcome | The owner |
|---|---|---|
| `command-b-drawers` | Accepted | No note passed on. |

The look under "Left for the owner" below is taken.

## Left for the owner

Overview and Discuss keep their rule: Overview keeps every drawer closed and
in Discuss the thread is the page, so Command-B is disabled there and says
why. A look on a frozen build is the owner's if wanted.
