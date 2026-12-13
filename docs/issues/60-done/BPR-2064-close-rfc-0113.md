---
schema: "implement-rfc.card.v1"
id: "BPR-2064"
title: "Verify and close RFC-BPR-0113"
status: "Done"
rfcs: ["RFC-BPR-0113"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07"],"milestone_plan":{"id":"local-draft-authoring-v1","path":"docs/rfcs/plans/local-draft-authoring-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2062--BPR-2071--3110069c9cbb.json","imported_from":"docs/rfcs/assets/local-draft-authoring-v1/cards/DRAFT-0003-close-edit-and-save.md","draft_title":"Close editing and saving in a local draft"}
depends_on: ["BPR-2062", "BPR-2063"]
closeout_for: ["RFC-BPR-0113"]
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"43d63eb4360326accfe694b0fb56a53bc4fa1723","evidence":{"kind":"command","detail":"`local_changes` (exact bytes: CRLF, no final newline; mode kept across a write); desktop course (Save writes, nothing staged); the Edit view is `suggestion_editor`, whose carets, box selection with virtual space and undo `qt_suggestion_editor_*` holds. [Ledger](../../verification/RFC-BPR-0113.md#remaining-criteria-2026-12-07-bpr-2063)"}},{"criterion":"AC02","outcome":"pass","revision":"43d63eb4360326accfe694b0fb56a53bc4fa1723","evidence":{"kind":"command","detail":"`local_changes` (changed on disk not overwritten; `interrupted_save`: a write stopped after 64 bytes leaves the old file complete, mode kept, nothing beside it); desktop course (changed on disk through the window: nothing written, the author's text kept, Reload offered and reads the disk)"}},{"criterion":"AC03","outcome":"pass","revision":"43d63eb4360326accfe694b0fb56a53bc4fa1723","evidence":{"kind":"command","detail":"`core_local_changes` (each reason); desktop course (a NUL-bearing file refused through the window with its reason)"}},{"criterion":"AC04","outcome":"pass","revision":"43d63eb4360326accfe694b0fb56a53bc4fa1723","evidence":{"kind":"command","detail":"Desktop course: Save selects the saved file and offers Refresh; the draft is unchanged until Refresh, which records a successor holding the saved blob and keeps the previous candidate"}},{"criterion":"AC05","outcome":"pass","revision":"43d63eb4360326accfe694b0fb56a53bc4fa1723","evidence":{"kind":"command","detail":"Desktop course (another file, Close, leaving the window: Save, Discard, Cancel; Discard writes nothing); `application_profile_multi_window_public_path` (the profile desktop's Close and Quit ask first)"}},{"criterion":"AC06","outcome":"pass","revision":"af839e73d89c98137e05450218208fab3ae2ccc5","evidence":{"kind":"command","detail":"Opening reads only; the write is the host's port; a review not in author state offers no Edit (`qt_workbench_window_*`); `architecture_boundaries`"}},{"criterion":"AC07","outcome":"pass","revision":"c6c156c0254c682790cb40e01e0218c60a3ec1d1","evidence":{"kind":"observation","detail":"Owner accepted binary-edit-reason, edit-changed-on-disk on the frozen build in session 87060aa21543d247117bfd661d7df8dc. See BPR-2063 for decision IDs. Earlier editor and Local Changes decisions are recorded in session 767b92339e278ea303b3836f21426fd3."}}]
---

# BPR-2064: Verify and close RFC-BPR-0113

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0113](../../rfcs/RFC-BPR-0113-edit-and-save-files-in-a-local-pr-draft.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`.

Acceptance assessment for editing and saving a file of a local draft.

## Intended verification

Judge every criterion on the composed application; keep the owner's look as its own recorded answer.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/local-draft-authoring-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `b0d54697a6db6b17b459a751515de60aff14d65d`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** In a local draft, Edit on a listed file opens the whole file in the existing code editor with several carets, box selection, virtual space and undo, and a saved edit is on disk byte for byte as edited, including CRLF and LF endings, tabs and a missing final newline, with the file's mode unchanged and nothing staged or committed. | `local_changes` (exact bytes: CRLF, no final newline; mode kept across a write); desktop course (Save writes, nothing staged); the Edit view is `suggestion_editor`, whose carets, box selection with virtual space and undo `qt_suggestion_editor_*` holds. [Ledger](../../verification/RFC-BPR-0113.md#remaining-criteria-2026-12-07-bpr-2063) | Pass | `af839e73d`; mode and editor evidence `43d63eb43` |
| **AC02:** Save writes only when the file on disk is what the editor last read or wrote. A file changed on disk since is not overwritten, the author's text is kept, and reload and keep-editing are offered. An interrupted save leaves a complete old or new file. | `local_changes` (changed on disk not overwritten; `interrupted_save`: a write stopped after 64 bytes leaves the old file complete, mode kept, nothing beside it); desktop course (changed on disk through the window: nothing written, the author's text kept, Reload offered and reads the disk) | Pass | `43d63eb43` |
| **AC03:** A deleted file, a link, a submodule, a path outside the root, a non-UTF-8 or NUL-bearing file, a file over 1 MiB and a filter- or LFS-qualified file each refuse Edit with that specific reason, and none is opened truncated or converted. | `core_local_changes` (each reason); desktop course (a NUL-bearing file refused through the window with its reason) | Pass | `af839e73d`; window `43d63eb43` |
| **AC04:** After a save the draft offers one refresh with the saved files selected. Accepting creates a successor candidate holding the saved bytes and retains the previous candidate; before that, the current candidate, its notes, evidence and tour are unchanged. | Desktop course: Save selects the saved file and offers Refresh; the draft is unchanged until Refresh, which records a successor holding the saved blob and keeps the previous candidate | Pass | `43d63eb43` |
| **AC05:** Leaving the editor, the draft or the application with unsaved edits asks first, and Discard writes nothing. | Desktop course (another file, Close, leaving the window: Save, Discard, Cancel; Discard writes nothing); `application_profile_multi_window_public_path` (the profile desktop's Close and Quit ask first) | Pass | `43d63eb43` |
| **AC06:** Opening, reading and resuming a local draft without pressing Save writes nothing to the worktree; a pull request review offers no Edit; and no Qt widget or model performs the write. | Opening reads only; the write is the host's port; a review not in author state offers no Edit (`qt_workbench_window_*`); `architecture_boundaries` | Pass | `af839e73d` |
| **AC07:** On a frozen build serving a local draft, the owner accepts the editor in Changes, its not-editable reasons and its changed-on-disk state. | Accepted 2026-11-13 (session `767b9233…`, `edit-view`): the view picker and the Edit view. On December 13 the owner accepted binary-edit-reason, edit-changed-on-disk in [[BPR-2063]]. | Pass | `c6c156c02` |

## Pulled forward (owner redesign, 2026-11-12)

Delivered on lane `claude/v0-5-0-prerelease-targets-52265d` under the owner's
redesign of local drafts ([accepted design](../../design/local-draft-pr-window-v1/README.md));
the RFC's amendment of 2026-11-12 is authoritative for scope. The
local-draft-authoring milestones must not build this again. Evidence:
[RFC-BPR-0113 ledger](../../verification/RFC-BPR-0113.md),
[RFC-BPR-0114 ledger](../../verification/RFC-BPR-0114.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Needs refreshing: the checklist still reads 'Not implemented', but the RFC-BPR-0113 ledger records AC01-AC04 and AC06 as passed or built and AC07 as accepted. Only AC05 is unbuilt.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Verification on 2026-12-13

The current editor and draft refresh meet AC01–AC07. The Save course retained the previous candidate, and the unsaved edit checks covered file changes, Close and Quit.
