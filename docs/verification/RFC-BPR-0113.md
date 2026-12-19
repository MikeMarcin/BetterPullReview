# RFC-BPR-0113 verification

Pulled forward with RFC-BPR-0114 by the owner's redesign of 2026-11-12
([accepted design](../design/local-draft-pr-window-v1/README.md); amendment in
the [RFC](../rfcs/RFC-BPR-0113-edit-and-save-files-in-a-local-pr-draft.md)).
Cards [[BPR-2062]], [[BPR-2063]], closeout [[BPR-2064]].

## What was built

Edit is the third view of the review bar's view picker in author state
(`view_picker`, its glyph a frame with a text caret). It shows the worktree's
file in the existing code editor (`suggestion_editor`) with no diff; the file
header has the dot, Not saved and Save (Reload when the file changed on disk);
the gutter marks added and changed lines and a wedge where lines went, dashed
while unsaved (`suggestion_editor::set_gutter_marks`, marks from
`core::line_marks`). Core `decide_editable` (deleted, not a file, link,
submodule, outside, over 1 MiB, not UTF-8, NUL, filtered) and `decide_save`
(write, changed on disk, unchanged). The write is `worktree_file_port`
(see RFC-BPR-0114's ledger). A refused file dims Edit with the reason as its
tooltip.

## Criteria (as amended)

| Criterion | Evidence | Result |
|---|---|---|
| AC01 | `local_changes`: Save writes CRLF and no final newline byte for byte; desktop course: Edit shows the file, an edit enables Save, Save writes it, nothing is staged | Pass for bytes; carets, box selection and undo are the existing editor's, not re-verified |
| AC02 | `local_changes`: a file changed on disk is not overwritten and the decision is `changed_on_disk` (Reload offered); the write is temporary file plus rename | Pass; an interrupted save has no course |
| AC03 | `core_local_changes`: each refusal | Pass in core; not every refusal is driven through the window |
| AC04 | A save is a worktree change; the candidate menu's Refresh records a successor | Built; no course saves then refreshes |
| AC05 | Leaving with unsaved edits does not ask yet | Not built |
| AC06 | Opening reads only; no Qt widget writes (the write is the host's through the port); a review not in author state has two segments and no Edit (`qt_workbench_window_*`) | Pass |
| AC07 | Owner look filed | Pending owner |

## Owner verdicts (attended session 6d00826a4d9c2ee08fe91321c2c1d521, handed back 2026-11-13T03:52:51Z)

Owner words verbatim. The frozen root `/Users/jaeger/local-draft-pr-window-v002.lyqc133b`
(from `be709f8e6c6a`) and host 75022 were removed after hand-back.

- `local-draft-pr-window`: **Reject** (decision `8fe04b44`, 2026-11-13T03:50:35Z, screenshot attached in the session)
> This whole local draft view just looks kind of amateur compared with the PR view, I thought we chose to stick with the PR view and just augment it. This seems like we tried to rebuild it and didn't do a great job.
- `home-1`: **Accept** (decision `753d927e`, 2026-11-13T03:41:14Z, screenshot attached in the session)
> Looks good except there's something weird with selection. I can select both local draft and recently viewed and escape doesnt clear selection of either.
- `view-picker-and-edit`: **Reject** (decision `a4b84680`, 2026-11-13T03:52:47Z, screenshot attached in the session)
> Seems like we have no syntax highlighting. This useless files tab doesn't even update the file in the edit pane.
- `local-changes-commit-push`: **Reject** (decision `2c74ac41`, 2026-11-13T03:49:58Z, screenshot attached in the session)
> I don't know why Local Changes tab doesn't show up untless I go to a drop down and say show local changes. That drop down option seems unnecessrry just have the tab always. I also don't know why we don't have the search tab for find in files.
>
> I actually don't know what this files tab is for, seems just strictly worse than the files tab we already have for PRs. And strictly worse than the Local Changes tab.
> The average user won't need htis information, can hide it behind a disclosure.
- `agent-commit-message`: **Reject** (decision `016d90c7`, 2026-11-13T03:39:45Z, screenshot attached in the session)
> Nib isn't using agent accent color. And I think it belongs next to commit not subject.
>
> This tooltip box feels extra long. Actually severaal tooltip boxes feel super long.

What follows: the separate local-draft page is replaced by the pull request
window itself, with author-state additions only (round "local draft in the PR
window", 2026-11-12). Home 1 is accepted except the selection fault, which the
same round fixes.

## Local draft in the pull request window (2026-11-13)

The Edit view, Local Changes, staging, commit and push are now the pull request window's additions; see the [RFC-BPR-0108 ledger](RFC-BPR-0108.md#local-draft-in-the-pull-request-window-2026-11-13). Edit has syntax colours and follows the file chosen in Files, Local Changes or Search; the agent's nib is beside Commit in the agent accent (`qt_local_draft_window` holds it, with an accent inventory of Local Changes and the one-sentence tooltips).

## Owner verdicts (attended session 767b92339e278ea303b3836f21426fd3, handed back 2026-11-13T06:41:17Z)

All five looks accepted, two with notes; verbatim in the
[RFC-BPR-0108 ledger](RFC-BPR-0108.md#owner-verdicts-attended-session-767b92339e278ea303b3836f21426fd3-handed-back-2026-11-13t064117z).
The notes are follow-up [[BPR-2156]].

## Remaining criteria (2026-12-07, [[BPR-2063]])

Built on `worktree-agent-a1acca3d3fcd870da` from main at `0604cdd84`.
Frontend-design was loaded before the Qt work.

What was built:

- **The unsaved-edits question (AC05).** `local_draft_parts::settle_unsaved_edits`
  asks "Save your edits to “PATH”?" with Save (default), Discard and Cancel;
  its informative text says Discard writes nothing and that edits not saved
  are lost if BetterPullReview quits unexpectedly (the RFC's wording
  obligation). It is asked when the Edit view's file would be replaced (a
  file chosen in Files, Search or Changes), on the draft's Close and
  Discard…, when the created pull request replaces the draft in the window,
  and through `workbench_window::may_leave` when the window closes or the
  application quits (`profile_desktop`: the window's Close event and a
  person's Quit; a failure quit asks nothing). Save dispatches the save and
  leaves only once it wrote (a save count, `local_changes_projection::Saves`);
  a file changed on disk meanwhile keeps the author with their text and
  Reload. Discard returns the editor to what it read and writes nothing.
- **Save then refresh (AC04).** A save that wrote makes the draft read the
  worktree again with the saved file selected (`local_draft_workbench::observe_saved`),
  so the candidate menu's Refresh is offered; the draft record is untouched
  until it is pressed.
- **Courses.** An interrupted save (`interrupted_save` in `local_changes`: the
  file-size limit stops the new bytes after 64), the window's not-editable
  and changed-on-disk states, save-then-refresh and the unsaved-edits
  question in `application_local_draft_author_desktop_public_path`; Close and
  Quit through the real profile desktop in
  `application_profile_multi_window_public_path`.
- **Look scaffolding (AC07).** The author fixture commits `docs/diagram.bin`
  (it holds a NUL byte); `BPR_ATTENDED_LOCAL_DRAFT_CHANGE_ON_DISK=PATH` makes
  the author look open PATH in Edit and then change it on disk.

| Criterion | Evidence (2026-12-07, dev Debug, macOS, at `43d63eb43`) | Result |
|---|---|---|
| AC01 | `local_changes`: exact CRLF bytes and no final newline; `interrupted_save` keeps the file's mode across a write; the desktop course writes the edit and stages nothing. The Edit view is `suggestion_editor`, whose several carets, Alt+Shift box selection with virtual space and undo to the exact bytes are held by `qt_suggestion_editor_*` (`virtual_space_only_in_a_box`, the multi-caret course) | Pass |
| AC02 | `local_changes` `interrupted_save` (the size limit stops the write after 64 bytes: a failure is reported, the old file complete with its mode, no `.bpr-save` left; the next save writes the whole file). Desktop course: the file changed on disk after the author's edit; Save writes nothing, the author's text stays, Reload is offered and reads the disk. Counterfactual: before this round the window lost the author's text here (a later projection naming an earlier save of the same file marked the edits saved), and the course failed at "changed on disk: … the author's text kept" | Pass |
| AC03 | `core_local_changes` (every reason); desktop course through the window: `docs/diagram.bin` (a NUL byte) dims the Edit icon, tooltip "Not editable: it holds a NUL byte.", nothing of it opened | Pass (the other reasons in core) |
| AC04 | Desktop course: after Save the draft reads the worktree again, `docs/addresses.md` is selected and Refresh is offered; the draft record equals the one before the save; the candidate menu's Refresh records candidate 2 with the saved file's blob (`git hash-object`), candidate 1 retained (`SAVE_THEN_REFRESH candidates 1 -> 2`) | Pass |
| AC05 | Desktop course with the question answered by the course: another file chosen in Changes asks first, Cancel keeps the file and its edits; leaving the window asks, Cancel keeps it; the draft's Close asks, Cancel stays; Discard opens the other file and the disk is unchanged; Discard on leaving the window writes nothing; Save writes the edits and then opens the other file. `application_profile_multi_window_public_path`: the real profile desktop's Close and Quit ask first and Cancel keeps the window and the application; Save's continuation closes the window | Pass |
| AC06 | Unchanged since `af839e73d` | Pass |
| AC07 | Accepted 2026-11-13: the view picker and the Edit view (`edit-view`, session `767b9233…`). Not yet asked: the not-editable reason and the changed-on-disk state | Pending owner (two looks) |

Runs: `local_changes`, `application_local_draft_author_desktop_public_path`,
`application_profile_multi_window_public_path`, `architecture_boundaries`,
`test_waits_contract` (`scripts/verify_test_waits.py`), the documentation gate.
Not run: the whole suite, Windows and Linux.

## Owner review on 2026-12-13

Session `87060aa21543d247117bfd661d7df8dc` returned through event 21.
The reviewed revision was `c6c156c0254c682790cb40e01e0218c60a3ec1d1`.

- Accepted `binary-edit-reason` (`551527e2-467f-414e-bbba-46a88f67dbd7`).
- Accepted `edit-changed-on-disk` (`ddf52ec3-959f-4d3c-8431-59fb58b063a8`).

AC07 now passes. The earlier acceptance of Edit and the view picker stands. The desktop test, profile Close and Quit, both suggestion editor scales, local changes, core decisions and architecture boundaries passed again on macOS.

## Owner amendment of 2026-12-18: line numbers, Find, Find and Replace

[[BPR-2672]] built the amendment; its card holds the criteria and the runs.

- **Gutter.** `suggestion_editor::set_line_numbers` numbers every line with a
  review pane's measure (the code font's widest digit for every digit of the
  last line's number, the panes' padding) on the theme's
  `code_gutter_background` in `code_line_number_text`. The comparison's marks
  of the amendment of 2026-11-12 were computed before and never painted: the
  Edit view's editor had no gutter widget. They are painted now.
- **Find.** `editor_find` presents the pane's `source_find_bar` over the
  file; the core decides the matches and steps (`find_in_text`,
  `first_match_from`, `step_text_find`, over `compile_source_match` and
  `scan_source_match`, always literal). `core::decide_find_key` names the
  editor while the Edit view stands, so View > Find, Next and Previous are
  the file's there and nowhere else.
- **Replace.** A replacement is the core edit `replace_ranges`, applied by
  the editing model: one undo step, the file's line endings kept, and unsaved
  until Save. Qt writes nothing.
- **Look scaffolding.** `--attended-local-draft-edit PATH` makes the tests-on
  author look open PATH in the Edit view and print
  `ATTENDED_LOCAL_DRAFT_EDIT_SHOWN`; `tests/fixtures/local-draft/make_edit_find_look.sh`
  grows `src/endpoint.cpp` past a hundred lines for it. The app source pin is
  resealed with that note.

Runs (dev Debug, macOS): `qt_local_edit_find_scale_100`, `_125` and `_200`,
`core_text_find`, `core_suggestion_text_editing`, `core_discuss_layout`, the
pane's and the report's Find courses, the author desktop course, the shortcut
catalogue's check, the composition contract's source inventory, the
architecture gate and the documentation gate. Not run: the whole suite,
Windows and Linux. The owner's look is prepared and not yet answered
(attended session `53df6e8bf2145e781affb79aa054e973`; the card has its state
directory and frozen root).

## Syntax colours of edited lines (BPR-2675)

The owner, accepting BPR-2672's replace look: "any change to the file seems
to break syntax highlighting for changed lines." [[BPR-2675]] fixed it; its
card holds the cause, the criteria and the runs.

- **Cause.** The Edit view adopted a classification only for the text read
  from disk while nothing was unsaved (`local_draft_parts::adopt_edit_syntax`),
  and asked for one only when a projection changed that text; the editor
  coloured a line only while it equalled a classified line. An edited line
  was plain until a save and the next projection.
- **Carry.** `suggestion_editor` keeps the colours shown per line and moves
  them across each edit: what stands before and after the change keeps its
  colours, and text typed inside a token takes the token's.
- **Ask again.** Once typing pauses (`edit_syntax_pause_ms`), the Edit view
  asks the window's syntax dispatch, the same host as the panes', for its
  text as edited, and adopts an answer only for the text it holds then.
