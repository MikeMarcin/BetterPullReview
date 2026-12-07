---
schema: "implement-rfc.card.v1"
id: "BPR-2063"
title: "The editor in a local draft's Changes"
status: "Parked"
rfcs: ["RFC-BPR-0113"]
metadata: {"criteria":["AC01","AC04","AC05","AC07"],"milestone_plan":{"id":"local-draft-authoring-v1","path":"docs/rfcs/plans/local-draft-authoring-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2062--BPR-2071--3110069c9cbb.json","imported_from":"docs/rfcs/assets/local-draft-authoring-v1/cards/DRAFT-0002-the-editor-in-changes.md"}
depends_on: ["BPR-2062", "BPR-2021"]
parked_on: "human-review"
---

# The editor in a local draft's Changes

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0113](../../rfcs/RFC-BPR-0113-edit-and-save-files-in-a-local-pr-draft.md), criteria `AC01`, `AC04`, `AC05`, `AC07`, as amended 2026-11-12 (Edit is the view picker's third view, in author state).

Most of this card was delivered on the v0.5.0 lane
(`claude/v0-5-0-prerelease-targets-52265d`, owner redesign of 2026-11-12;
[accepted design](../../design/local-draft-pr-window-v1/README.md)): the Edit
view over the existing editor, Save, the changed-on-disk and not-editable
states, and the edited-since gutter marks. The owner accepted the view picker
and the Edit view in session `767b9233…` (`edit-view`, 2026-11-13). Evidence:
[RFC-BPR-0113 ledger](../../verification/RFC-BPR-0113.md).

What remained on 2026-12-07, and this card's scope from then:

- **AC05.** Leaving the Edit view's file (another file chosen in Files,
  Search or Changes), the draft (Close, Discard…, the created pull request
  opening in its place), the window or the application (Quit) with unsaved
  edits asks first. Discard writes nothing.
- **AC04.** A save is followed by one refresh offer with the saved file
  selected; accepting records a successor holding the saved bytes, and the
  draft is unchanged until then. No course saved and then refreshed.
- **AC07.** The owner's look at the two states the 2026-11-13 look did not
  ask about: the not-editable reason and the changed-on-disk state.

Dependencies: [[BPR-2062]] and [[BPR-2021]] are both Done (the card file of
BPR-2062 is in `60-done/`).

## Intended verification

`application_local_draft_author_desktop_public_path` on the fixture worktree:
edit, save, refresh, successor candidate; the unsaved-edits question on
another file, on Close and on leaving the window: Save, Discard and Cancel.
The look (AC07) is an attended review on a frozen build that opens on a local
draft, one question per state.

## Prepared looks (2026-12-07)

Frozen root `/Users/jaeger/bpr-0113-0114-remaining-looks.6acgrbgd` (tests-on,
fixture agent only), from `8962f8b42` before the lane's last rebase onto main
(the same code as `43d63eb43`); its launcher's `--check` passed, and both
variants below reached their lines offscreen. Two candidates, one question
each; the attended-review session is opened by the coordinator and recorded
here by ID only.

- Not-editable reason: `python3 /Users/jaeger/bpr-0113-0114-remaining-looks.6acgrbgd/launch.py`,
  choose `docs/diagram.bin` in Files, choose Edit.
- Changed on disk: `BPR_ATTENDED_LOCAL_DRAFT_CHANGE_ON_DISK=docs/addresses.md python3 /Users/jaeger/bpr-0113-0114-remaining-looks.6acgrbgd/launch.py`;
  the build opens `docs/addresses.md` in Edit and changes it on disk; type,
  then Save.
