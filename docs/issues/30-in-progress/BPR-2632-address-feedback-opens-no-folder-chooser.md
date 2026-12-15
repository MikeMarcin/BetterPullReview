---
schema: "implement-rfc.card.v1"
id: "BPR-2632"
title: "Address feedback on a pull request with no local draft switches to Author and at once opens a folder dialog: open Author on its Workflow tab, where the worktree row asks, and open no dialog by itself"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2632--BPR-2633--e38a12efb112.json","found_by":"owner, 2026-12-15: \"When I clicked address feedback it went to the author tab and immediately opened up a file/folder dialog which was confusing and wrong.\"","related_cards":["BPR-2105","BPR-2460","BPR-2571"],"related_rfcs":["RFC-BPR-0122"]}
---

# BPR-2632: Address feedback opens no folder chooser

## What is wrong

With no local draft associated with the pull request,
`core::decide_address_feedback` answered `choose_worktree` ("Ask for the
worktree with the folder chooser"), and `workbench_window::address_feedback`
switched to Author and called the folder chooser
(`QFileDialog::getExistingDirectory`, or the composition's
`WorktreeFolderChooser`) in the same press. From Home the press reached the
same code through `address_feedback_from_home`, `follow_address_feedback`
and a `QTimer::singleShot`. The owner pressed Address feedback and was
handed a system folder dialog with no context.

## Fix

- Core: the step is `ask_for_worktree` (stable name `ask_for_worktree`):
  Author opens on its worktree ask.
- Qt: the press opens Author on its Workflow tab and opens no dialog. The
  inline choices already there (Choose Existing…, Set Up a Worktree…, Use
  Found Worktree, in the Workflow tab's worktree row and in This update) are
  the ask. The press is kept (`FeedbackTabWanted`, `FeedbackEvaluationWanted`
  and the pull request asked for, `FeedbackWorktreeAsked`), so a folder given
  afterwards for the same pull request still opens on Feedback, and a refused
  folder keeps it so another can be given. Showing another pull request drops
  it; so does a new press, leaving the draft, or Feedback opening.
- The attended look stage (`src/app/main.cpp`), the public path
  (`tests/end_to_end/address_feedback_public_path.py`) and the live
  second-account course press Choose Existing… after Address feedback.
- RFC-BPR-0122 carries an owner correction and the product contract says
  the press opens Workflow and no chooser.

## Acceptance

- AC1. With no associated draft, pressing Address feedback (header button or
  Pull Request menu) opens no folder chooser and no modal dialog, and leaves
  the window in Author on its Workflow tab with Choose Existing… and Set Up a
  Worktree… shown.
- AC2. Choose Existing… pressed after it opens the chooser; a folder given
  goes to the host and the press still waits to open Feedback; another pull
  request shown drops it.
- AC3. Through the application: the address-feedback public path sees the
  press open Author on Workflow with no chooser, then reaches Feedback for
  matching and ahead worktrees and the named refusals for the others.
- AC4. The documentation gate passes with RFC-BPR-0122 and the product
  contract amended.
