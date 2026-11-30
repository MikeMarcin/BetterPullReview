---
schema: "implement-rfc.card.v1"
id: "BPR-2434"
title: "Beside a report in front, the Comments drawer holds no file's comments"
status: "Done"
rfcs: []
depends_on: ["BPR-2258", "BPR-2375", "BPR-2385", "BPR-2391", "BPR-2399"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","defect":true,"mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"a13639ca8","reservation":"docs/issues/_reservations/BPR-2434--BPR-2434--903eeb90ade1.json","origin":"owner, 2026-11-30: \"Scrolling comments drawer for another file while on the review tab feels broken because it doesn't always move from your gesture with the draft open. Either we need to make the drawer always scroll in that scenario when you do a scroll gesture or we need to not draw comments drawer for another file when on the review tab. Latter is probably easier.\"","related":["BPR-2258","BPR-2375","BPR-2385","BPR-2376","BPR-2399"],"acceptance":["AC1","AC2","AC3","AC4","AC5"]}
---

# BPR-2434: Beside a report in front, the Comments drawer holds no file's comments

## The owner's words

"Scrolling comments drawer for another file while on the review tab feels
broken because it doesn't always move from your gesture with the draft open.
Either we need to make the drawer always scroll in that scenario when you do
a scroll gesture or we need to not draw comments drawer for another file when
on the review tab. Latter is probably easier."

The owner's preference, the latter, is what this card does.

## Which surface

"The review tab" is a review's report in front in Review: the Fixture agent's
"Review this pull request" opens as a document tab titled "Review of #…"
(RFC-BPR-0128), and Draft comment on one of its findings ([[BPR-2258]]) makes
the draft behind it and opens the draft's composer in the Comments drawer
beside it ([[BPR-2375]]). That drawer held the comments of the file behind
the report, the "another file": the file's code is hidden while the report
is in front, yet the drawer's notes still hung from its lines. Finish your
review (the review sheet and its expanded page) is not it: the expanded page
is in Discuss, where the drawer is the pull request's list, and the sheet
closes before any Go to draft goes on.

## Cause

Beside the code a wheel over the drawer moves the code and the notes follow
it ([[BPR-1290]]); only what the code cannot take is the notes' own
overflow. With the report in front that code is hidden. Measured on main's
source with the draft just made beside the report, three wheel turns of 120 px
down and then three up: offscreen the open composer went from 83 to -112 and
back to 154, not to 83; under Cocoa from 123 to -112 and back to 123. The
reader's gesture moved a code they could not see, and the drawer followed it
or not by how far that code could go.

## Change

- Core (`src/core/include/bpr/core/workbench_interaction.hpp`,
  `src/core/src/workbench_interaction.cpp`):
  `decide_comments_drawer_content(workbench_modality, bool aReportInFront)`
  decides what the Comments drawer holds: in Review with a report in front,
  `none_beside_report`; otherwise `notes`. Discuss and Threads list the pull
  request's comments whatever tab is active.
- Qt (`github_conversation_panel`): `set_beside_report` shows a page of its
  own in place of the notes, "A report is in front. A file's comments show
  here when its tab is.", and back. The notes are kept as they were and
  measured again when shown.
- Window (`workbench_window::apply_comments_drawer_content`, called when the
  report's tab comes in front or leaves, and from `apply_modality_surface`)
  asks the core and tells the panel.
- Draft comment on a report still makes its draft behind the report; the
  draft is not drawn beside it. Go to draft brings the file's own tab in
  front (as [[BPR-2385]] made it), turns the tray to Comments and opens the
  draft whole in view, and the reader's scroll then moves the drawer with the
  code.

Docs: `docs/ux/ai-experience.md` (Draft comment, the drawer beside a report),
`docs/ux/workbench-specification.md` (the composed course's Comments states).

## Acceptance

- AC1. With a report in front in Review, the Comments drawer holds none of
  the file behind it, with a draft open in that file or not, after Draft
  comment, and at every drawer width the composed course drags it to.
- AC2. With the file's tab in front again (Go to draft, or the tab), the
  drawer holds the file's comments, the draft open whole in view, and the
  reader's scroll over the drawer moves it down and back up.
- AC3. Discuss, Threads and Overview keep their comments whatever tab is
  active.
- AC4. Every drawer state still fits: the Qt fit sweep and the composed
  drawer course, with the new state.
- AC5. The format check passes on the changed C++ files and clang-tidy
  reports nothing on a changed line.

## Verification

macOS arm64, dev preset (Debug), offscreen, Fixture agent only. Lane commit
a13639ca8 on main `ec52d6811`.

| Criterion | Check | Result |
|---|---|---|
| Reproduced | On main's source, `application_report_draft_reveal_public_path` with a probe after Draft comment: "wheel down moved the card 83 -> -112, wheel up -112 -> 154" (Cocoa: 123 -> -112 -> 123), the drawer beside the report holding the file behind it with the draft open | as the owner saw |
| Reproduced | The new checks with the window not asking the core (the panel never told): `application_report_draft_reveal_public_path` "drafted, the report in front: the Comments drawer holds the comments of the file behind the report"; `application_composed_drawer_fit_scale_100` "beside the report the Comments drawer holds no file's comments" | fail |
| AC1, AC2 | `application_report_draft_reveal_public_path`: after Draft comment the report is in front, the tray on Comments, and the drawer holds no file's comments; the report brought in front of the long file with its draft open: the same; Go to draft from there opens the draft whole (card 157 to 418 of a 565 px drawer, its line at 161) and three wheel turns down then up move it 157 -> 8 -> 157 | pass |
| AC1, AC4 | `application_composed_drawer_fit_scale_100`: new state `comments-beside-report` (the review's report opened from its card, Comments chosen) swept at 280, 300, 340 and 420 px and in the narrowest window, 0 faults; the renderer's tab in front again, the drawer holds its comments | pass |
| AC3 | `core_workbench_interaction` > `test_the_comments_drawer_beside_a_report`: Review with a report: none; Review with a file: notes; Overview, Discuss, Threads: notes with or without a report | pass |
| AC4 | `qt_drawer_surfaces_fit_scale_100`, `_200`: Comments beside a report at 280 and 760 px in the four themes | pass |
| Not broken | `qt_github_conversation_panel`, `qt_conversation_cards_view`, `qt_composed_inline_drawer_scale_100`, `qt_workbench_window_scale_100`, `application_agent_keep_action_public_path`, `application_follow_up_public_path` (changed: it read, edited and deleted drafts in the drawer beside the report, which no longer shows them; it now reads them from the review's list of drafts and changes, deletes and closes them in the drawer reached through Go to draft) | pass |
| Docs | `python3 scripts/verify_documentation.py --root .` (board_model from the main checkout's deployed skill): `DOCUMENTATION_OK` | pass |
| AC5 | `_coding-standard/scripts/format.py` (clang-format 22.1.8) on the changed C++ files; `_coding-standard/scripts/tidy.py` on the nine changed translation units: no finding | pass |

## Limits

- This changes [[BPR-2375]]'s AC1, which asked for the draft made from a
  report to be whole in the drawer "with the report in front". It is now
  made behind the report and shown by Go to draft.
- The other way the owner named, making the drawer always follow a scroll
  gesture while it holds another file, was not done.
- `application_composed_drawer_fit_scale_200`, `_cocoa` and
  `qt_drawer_surfaces_fit_scale_125` were not run. The production app
  manifest pin and the case inventories were not resealed (the coordinator's).
- No owner look was prepared in this round.
