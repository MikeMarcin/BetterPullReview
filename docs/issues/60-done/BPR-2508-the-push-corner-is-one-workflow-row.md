---
schema: "implement-rfc.card.v1"
id: "BPR-2508"
title: "Author's Changes tab no longer has a second publication area in its corner: where the branch stands is one Workflow row, and the push command hides behind Show command"
status: "Done"
rfcs: ["RFC-BPR-0111"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2507--BPR-2508--416293c8a5e9.json","kind":"defect","found_by":"owner, 2026-12-04, Author on an opened draft worktree: \"In the author mode for an opened draft work tree, this bottom left corner area has a separate up-to-date thing and a check again and displays a long git push command line. I don't understand what any of this is and why it's not part of workflow if we need it and certainly we don't need to show that big ass git command line by default.\"; then: \"That's actually a different publication area. My card described the one in the workflow drawer, hence my confusion even further.\"","related_cards":["BPR-2507","BPR-2156","BPR-2196"],"related_rfcs":["RFC-BPR-0111","RFC-BPR-0113"],"frontend_design":"frontend-design:frontend-design loaded before the Qt change; the row reuses the Workflow drawer's own row, button and command line (the handed-off command's look), no new visual language","owner_step":"none asked; no frozen look was made for this card"}
acceptance: [{"criterion": "AC1: in Author the Changes tab has no status line, Check Again or push command in its corner", "outcome": "pass", "revision": "lane worktree-agent-a05cd80f94bce5429 over main c6a3f90a4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_local_draft_window$'", "detail": "an_associated_draft_is_on_github: the Changes panel's push state, Push and command are not visible, and its visible words hold no 'Up to date', 'Check Again' or 'git push'. The controls stay, unshown, in localChangesPushBox; application_local_draft_author_desktop_public_path still pushes and checks through them and passes."}}, {"criterion": "AC2: where the worktree's branch stands is a Workflow row; Push is offered there only while commits wait, and it is the same push", "outcome": "pass", "revision": "lane worktree-agent-a05cd80f94bce5429 over main c6a3f90a4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_author_mode|qt_local_draft_window)$'", "detail": "core test_the_push_row: no row without the author's worktree read; up to date is observed and offers nothing; ahead offers Push and the row sits before the pull request's; behind offers nothing (nothing forced); a local draft has no second row, its branch row carries Push. Qt: up to date, the row is observed with no Push; unread, the row says 'Not read from GitHub yet' and offers 'Compare with GitHub' (stated purpose, no Check Again), which presses the Changes tab's own control; ahead, Push shows and pressing it presses the same control."}}, {"criterion": "AC3: no git command text is visible by default; it shows behind Show command, with Copy, only when the push must be run by hand", "outcome": "pass", "revision": "lane worktree-agent-a05cd80f94bce5429 over main c6a3f90a4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_draft_window|qt_drawer_surfaces_fit_scale_(100|125|200))$'", "detail": "With commits to push and BetterPullReview's Git allowed there is no 'git push' text and no Show command. With Git declined, Show command appears and the command is still not visible; pressed, the read-only line and Copy show. qt_drawer_surfaces_fit: the local draft's Workflow with Push and the long push command opened fits the drawer at 280 and 760 px in each theme, at 100, 125 and 200."}}, {"criterion": "AC4: a draft associated with a pull request opened from GitHub shows neither publication area nor Check Again", "outcome": "pass", "revision": "lane worktree-agent-a05cd80f94bce5429 over main c6a3f90a4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_local_draft_window$'", "detail": "Held with BPR-2507 AC1: the publication area hidden and no 'Check Again' anywhere in the Workflow page or the Changes tab. Push stays on the row while commits wait (see the card's judgement)."}}]
---

# BPR-2508: The push corner is one Workflow row

## What the owner saw (2026-12-04)

In Author on a draft opened into a worktree, the bottom-left corner of the
window held "● Up to date with origin/…", a Check Again button and the
whole `git push <url> <branch>:refs/heads/<branch>` line, separate from the
Workflow drawer's publication area ([[BPR-2507]]). The owner could not tell
what it was or why it was not part of Workflow.

## Why there were two

They answer different questions, from different hosts:

- The Workflow drawer's publication area (`local_draft_publication_area`,
  RFC-BPR-0111) is about *creating the pull request*: it checks GitHub for
  the branch at the candidate's commit and creates the draft pull request.
  It is a local draft's, and [[BPR-2507]] hides it once the draft is on
  GitHub.
- The corner was the foot of the Changes tab (`local_changes_panel`,
  RFC-BPR-0113, [[BPR-2156]]): the Commit box's push line. It says where
  the worktree's branch stands against GitHub's branch (not checked, not on
  GitHub, N ahead, up to date, behind, diverged) and its one button is Push,
  or Check Again (read GitHub's branch again) when there is nothing to
  push. Under it the push it runs was always printed. It is how commits made
  in the worktree reach the pull request. Its state is needed; its corner,
  Check Again and the always-printed command are not.

## What changed

- The corner is gone. `local_changes_panel` keeps its status line, Push and
  command inside one hidden `localChangesPushBox`: the same push still runs
  from the Workflow row, the branch menu's Push and Author's Publish
  update…, which press it.
- `core::decide_author_checklist` takes the worktree's push decision
  (`checklist_facts::Push`, only when the author's own worktree was read)
  and, on a pull request (`draft_pull_request`, `open_pull_request`), adds a
  row `push`, "Your commits are on GitHub", before the pull request's row:
  seen when up to date, not yet otherwise. `PushOffered` is true only while
  commits wait (ahead, or the branch not on GitHub) and Push can run. A
  local draft has no second row: its "Branch is on GitHub" row carries Push.
- The Workflow row says where the branch stands ("Seen on GitHub", "Commits
  here to push", "The branch is not on GitHub yet", "GitHub has commits this
  branch does not", "Not read from GitHub yet") and offers Push only while
  `PushOffered`. There is no Check Again: the window reads GitHub's branch
  itself.
- The push command shows only when a manual push is required, the author
  having declined BetterPullReview's Git, and then only behind Show command,
  with Copy (the handed-off command's read-only line).
- The window decides Author's checklist again whenever the worktree's state
  changes (`present_local_changes`), so the row follows the branch.

## Judgement made on the lane

The coordinator asked that an associated draft get no publish, push or
Check Again UI. Creation and checking are gone for it ([[BPR-2507]]), and
Check Again is gone everywhere. Push is kept on the row while commits wait,
because it is the only way commits made in the worktree reach a draft pull
request (a draft's handoff is Ready for review, not Publish update). It is
not shown when the branch is up to date.

## Acceptance

- AC1. In Author, the Changes tab has no status line, Check Again or push
  command in its corner.
- AC2. Where the worktree's branch stands is a Workflow row; Push is offered
  there only while commits wait, and it is the same push.
- AC3. No git command text is visible by default; it shows behind Show
  command, with Copy, only when the push must be run by hand.
- AC4. A draft associated with a pull request opened from GitHub shows
  neither publication area nor Check Again.
