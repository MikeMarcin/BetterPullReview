---
schema: "implement-rfc.card.v1"
id: "BPR-2632"
title: "Address feedback on a pull request with no local draft switches to Author and at once opens a folder dialog: open Author on its Workflow tab, where the worktree row asks, and open no dialog by itself"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2632--BPR-2633--e38a12efb112.json","found_by":"owner, 2026-12-15: \"When I clicked address feedback it went to the author tab and immediately opened up a file/folder dialog which was confusing and wrong.\"","related_cards":["BPR-2105","BPR-2460","BPR-2571"],"related_rfcs":["RFC-BPR-0122"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "91deeae37", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_address_feedback|qt_workbench_window_scale_100|qt_workbench_window_scale_200_wide)$'", "detail": "test_the_author_worktree_row: from Review with Author last on Tour, the header's Address feedback leaves the chooser count at 2 with no active modal widget, and the window is in Author on Workflow (tab 0) with Choose Existing… and Set Up a Worktree… shown in the row and This update; the Pull Request menu's Address Feedback opens no chooser either. core_address_feedback: decide_address_feedback(true,false) is ask_for_worktree, stable name ask_for_worktree. 3 of 3 pass."}}, {"criterion": "AC2", "outcome": "pass", "revision": "91deeae37", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_workbench_window_scale_100$'", "detail": "Choose Existing… in This update after the press opens the chooser (count 3), cancelled chooses nothing and address_feedback_asking() stays true; the row's Choose Existing… with a folder sends /work/feedback to the host, still asking; presenting pull request #8 drops the press. With a draft associated the press opens it and asks for no folder (count unchanged)."}}, {"criterion": "AC3", "outcome": "pass", "revision": "91deeae37", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_address_feedback_public_path|application_feedback_evaluation_desktop_public_path|application_feedback_response_desktop_public_path|application_review_round_trip_composition_contract|application_native_notification_attended_contract|application_native_appearance_probe_contract|application_review_progress_push_contract)$'", "detail": "address_feedback_public_path, all six worktrees: ATTENDED_ADDRESS_FEEDBACK_ASKED:chooser=0:mode=author:tab=Workflow:choose=1, then matching and ahead open on Feedback and are reopened without a folder, behind, diverged, wrong branch and wrong repository are refused by name, and no worktree changes. The two feedback desktop courses (associated drafts) pass unchanged. The round-trip composition digest is resealed for main.cpp's stage only; the three other contracts that read main.cpp pass. test_live_second_account_course compiles; it is opt-in and live, and was not run."}}, {"criterion": "AC4", "outcome": "pass", "revision": "91deeae37", "evidence": {"kind": "command", "command": "python3 scripts/verify_documentation.py --root .", "detail": "DOCUMENTATION_OK with the RFC-BPR-0122 owner correction and the product contract's Address feedback paragraph amended. clang-format 22 check passes on the nine changed C++ files; clang-tidy --warnings-as-errors passes on all seven changed translation units after two findings already on main in workbench_window_tests.cpp (lines_action naming, an unused lateRow) were fixed."}}]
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
  second-account course press Choose Existing… after Address feedback. The
  round-trip composition contract's production source digest is resealed
  for that stage (91deeae37).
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
