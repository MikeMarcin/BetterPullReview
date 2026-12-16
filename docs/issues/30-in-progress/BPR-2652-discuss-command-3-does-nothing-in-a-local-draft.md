---
schema: "implement-rfc.card.v1"
id: "BPR-2652"
title: "Discuss (Command-3) does nothing in a local draft opened from its pull request"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2652--BPR-2653--78cfaed553ef.json","found_by":"owner, 2026-12-16, attended session 29993bc4f280f1f875d47937854b3b35 on a frozen tests-on build of main d4f8042e2 (bpr-fixtures/conversations#418 opened as a local draft with a worktree, in Author with the Feedback report in front): \"discuss (cmd+3) doesn't work at all.\"","related_cards":["BPR-2645","BPR-2196","BPR-2576","BPR-2632","BPR-2634"],"related_rfcs":["RFC-BPR-0122","RFC-BPR-0146"]}
acceptance: []
---

# BPR-2652: Discuss (Command-3) does nothing in a local draft opened from its pull request

## What was wrong

The owner, on a frozen tests-on build of main d4f8042e2, on
bpr-fixtures/conversations#418 opened as a local draft with a worktree, in
Author with Feedback's report in front: "discuss (cmd+3) doesn't work at
all."

The same kind of gap as [[BPR-2645]], one layer over. The modes are the
strip's own actions (`reviewModality*Action`, Command-1 to Command-4) and
its segments, not workbench commands, so `workbench_window::command()` is
not involved. Two pieces of the window decided Discuss for a local draft on
their own, and neither asked whether its pull request exists:

- `show_local_draft` disabled Discuss's action for every draft with "Waits
  until the pull request exists." So Command-3 was a disabled shortcut and
  did nothing, in every mode of every draft, including one Address feedback
  opened from a pull request that exists and whose conversation the window
  had just read. The core already said otherwise: `author_case` names such a
  draft a pull request of the author's, not a `local_draft`, and RFC-BPR-0122
  speaks of leaving Author for Discuss; design `local-draft-pr-window-v1`
  dims Discuss only "before the pull request exists".
- `choose_modality`'s draft branch turned Discuss into Review. Disabling the
  action left the segment's button enabled, so a click on Discuss in a draft
  showed Review.

A pull request read from GitHub was not affected: Command-3 and the segment
enter Discuss from Overview, Review and Author. The window's View menu has
no mode items, so there was no menu path to fix.

## Change

- The core decides (`core::discuss_refusal_of`, `author_mode.hpp`): a pull
  request window offers Discuss; a local draft offers it once its pull
  request exists (`draft_on_github`) and the window has read that pull
  request's conversation (same owner and repository without regard to ASCII
  case, same number). Otherwise it names why: `no_pull_request` or
  `conversation_unread`.
- The window asks it (`discuss_refusal`, `apply_discuss_offer`) when a draft
  shows or leaves, when its projection changes and when a pull request is
  read or cleared. `modality_control::set_discuss_refusal` disables the
  action and the segment together and gives both the reason as tooltip:
  "Discuss waits until the pull request exists." or "Discuss waits until
  the pull request's conversation is read." A Discuss shown when the offer
  goes away gives way to Review.
- `choose_modality`'s draft branch enters Discuss when offered and places
  the conversation panel and page as a pull request's Discuss does
  (`apply_modality_surface`), and puts them back on leaving. The draft's
  surface no longer covers Discuss's page with the comparison. Discuss
  refused is still Review for a programmatic entry (a draft reopened where
  it was left).
- In the draft's Discuss, Hide Drawers is disabled with Discuss's reason,
  as in a pull request's.

## Tests

`tests/adapters_qt/discuss_every_mode_tests.cpp`, ctest
`qt_discuss_every_mode`: the window on the real core, keys delivered through
the window system. Someone's pull request from Overview and Review, the
viewer's own from Overview, Review and Author; Address feedback's draft with
Feedback's report in front and the keyboard in it, then from Author, Review
and Overview, and back with each mode's key; the segment as well as the key.
A draft with no pull request and a draft whose pull request is not read:
both disabled with their reason, Command-3 changes nothing in Author, Review
and Overview; reading the pull request then offers Discuss, and leaving the
draft restores Discuss's own tooltip. `core_author_mode` covers
`discuss_refusal_of`.
