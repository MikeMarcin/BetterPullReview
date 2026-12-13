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

## Attended review 2026-12-12

AC07 awaits the owner's decisions in session `87060aa21543d247117bfd661d7df8dc`.
The replacement build supersedes the December 7 launch instructions.
Its state is at
`/Users/jaeger/.attended-review-state/bpr-local-author-20261212.PSGBF7oW/state`.
The frozen source is `c6c156c0254c682790cb40e01e0218c60a3ec1d1`,
the revision of the offscreen renders. Each launch opens a fresh sample
draft using a local remote and the fixture agent. Its launcher checks
passed, and both private HTTPS and loopback served the ready candidates.

The two questions cover the reason Edit is unavailable on
`docs/diagram.bin` and the changed-on-disk warning with Reload on
`docs/addresses.md`. The launcher reached the local draft and independently
reported the external change to the second file.
