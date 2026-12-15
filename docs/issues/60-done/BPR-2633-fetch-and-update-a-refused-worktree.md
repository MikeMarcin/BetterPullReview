---
schema: "implement-rfc.card.v1"
id: "BPR-2633"
title: "Use Found Worktree refuses a checkout that lacks the pull request's head (a merge made on GitHub) with no way on: offer Fetch and Update beside the refusal, which fetches the head and fast-forwards the branch only when the tree is clean and the move is a fast-forward, then judges the worktree again"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2632--BPR-2633--e38a12efb112.json","found_by":"owner, 2026-12-15: \"When I went to the author tab and clicked use found worktree it told me that my local checkout didnt have the commit, that's because i did a merge from master using the github interface. It had no recovery mechanism even though it could offer to run git pull for me.\"","related_cards":["BPR-2460","BPR-2510","BPR-2632"],"related_rfcs":["RFC-BPR-0122"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "d217162ab", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_author_worktree|core_address_feedback|core_local_changes)$'", "detail": "test_fetch_and_update: plan_worktree_update only for head_missing and behind (diverged, same, ahead and another branch get none), its fetch and merge --ff-only commands exactly, a fork's head from its base as refs/pull/128/head; decide_worktree_update fast-forwards only behind, clean and with nothing in progress, otherwise refuses operation_in_progress, uncommitted_changes, diverged, head_not_fetched, other_branch, no_branch; untracked files alone do not block; the offer only with the author's Git, a plan and idle. 3 of 3 pass."}}, {"criterion": "AC2", "outcome": "pass", "revision": "d217162ab", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(author_worktree|local_changes|local_draft_change_run|application_local_draft_author_desktop_public_path)$'", "detail": "author_worktree (/usr/bin/git, scratch bare repository, network denied) prints fetch-and-update:pass: main merged into agent/update on the hosted side; head_missing with a plan; a forged --no-ff refused as malformed before it runs; a failed fetch refused in Git's words with HEAD unchanged; a modified tracked file refused as uncommitted_changes with the file, HEAD and stash list unchanged; through author_worktree_host the behind refusal offers Update, update() shows updating and no other offer, then the worktree is at the merge with main's file, no commit of its own, no post-merge hook, adopted once and offered Open; a later diverged branch refused and not offered again, the author's commit kept and the tree clean. 4 of 4 pass."}}, {"criterion": "AC3", "outcome": "pass", "revision": "d217162ab", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_workbench_window_scale_100|qt_workbench_window_scale_200_wide|qt_drawer_surfaces_fit_scale_(100|125|200)|application_address_feedback_public_path|application_review_round_trip_composition_contract)$'", "detail": "test_the_author_worktree_row: no Fetch and Update beside other_branch; with head_missing and a plan the row's authorUpdateWorktree and This update's workbenchAuthorUpdateWorktree show, their tips name both commands, each press dispatches (count 1, then 2); updating shows Fetching and updating the worktree… and offers nothing; uncommitted_changes names it and offers it again; diverged offers none and says it cannot be fast-forwarded. The drawer course draws the refused row with Fetch and Update whole at every width and scale. The address-feedback public path's behind and diverged words are updated and pass with every worktree unchanged. 8 of 8 pass."}}, {"criterion": "AC4", "outcome": "pass", "revision": "d217162ab", "evidence": {"kind": "command", "command": "python3 scripts/verify_documentation.py --root .", "detail": "DOCUMENTATION_OK with RFC-BPR-0122's owner correction and the product contract's A worktree for my pull request amended. cmake --build --preset dev passes; clang-format 22 check passes on the 17 changed C++ files; tidy.py --warnings-as-errors passes on the 11 changed translation units; architecture_boundaries, architecture_boundary_contract and architecture_boundary_entry_contract pass with arch.author-worktree-commands requiring --ff-only and merge.autoStash=false."}}]
---

# BPR-2633: Fetch and Update a refused worktree

## What is wrong

`core::decide_worktree_choice` refuses a chosen or found checkout whose
branch lacks the pull request's head commit (`head_missing`) or is behind it
(`behind`), and by design (BPR-2460, BPR-2510) nothing fetched or moved it.
The row said "Pull …, then choose it again" and offered nothing. The owner
had merged the base into the pull request's branch with GitHub's own button,
so every local checkout lacked the new head, and Use Found Worktree stopped
there.

## Fix

- Core (`author_worktree.hpp`): `plan_worktree_update` plans, for a verdict
  refused with `head_missing` or `behind`, the fetch of the pull request's
  head (its head branch from the head remote, or a fork's
  `refs/pull/N/head` from the base remote) and one
  `make_worktree_fast_forward_command`
  (`git -c core.hooksPath=/dev/null -c merge.autoStash=false merge --ff-only --no-stat <head>`).
  `decide_worktree_update` takes what the host read after the fetch
  (`worktree_update_facts`) to a typed step: `judge` (at or ahead of the
  head), `fast_forward` (behind, clean, nothing in progress) or `refuse`
  with `head_not_fetched`, `no_branch`, `other_branch`, `diverged`,
  `operation_in_progress` or `uncommitted_changes`. `blocks_fast_forward`
  counts every staged or unstaged change but an untracked file (Git refuses
  to overwrite one). `worktree_update_mends` names the refusals the offer
  stands beside, including a failed fetch, uncommitted changes, an unfinished
  merge or rebase, a refused fast-forward and a stop, so it can be pressed
  again; never diverged history. `decide_worktree_offer` gains
  `Updatable`/`Update`; `worktree_activity::updating` is new.
- Application: `adopt_pull_request_worktree` attaches the plan to such a
  refusal (`author_worktree_outcome::Update`). `update_pull_request_worktree`
  runs the plan's fetch, reads `has_commit`, `status`, `history_in_progress`
  and the two commit counts through `author_git_port`, asks the core, and
  runs only its fast-forward. `author_worktree_host::update` runs it on the
  author-Git lane and judges the folder again, so an accepted one is bound
  and handed to the window. The port gains `fast_forward`; the installed
  runner runs exactly the command the core rebuilds and refuses any other.
- Qt: **Fetch and Update** stands in the Workflow tab's worktree row
  (`authorUpdateWorktree`) and in This update (`workbenchAuthorUpdateWorktree`)
  while the core offers it; its tip names both commands. The refusals'
  words say what it does and, for each refusal it gives, that nothing in the
  worktree changed. No widget runs Git.
- `arch.author-worktree-commands` now requires `--ff-only` and
  `merge.autoStash=false` in the core's commands and refuses `--no-ff`,
  `--autostash`, `--squash`, `reset` and `stash` there.
- RFC-BPR-0122 carries an owner correction and the product contract's
  "A worktree for my pull request" describes Fetch and Update.

## Acceptance

- AC1. The core plans an update only for `head_missing` and `behind`
  (diverged, at, ahead and another branch get none), fetches a fork's head
  from its base, and decides fast-forward only when behind, clean and with
  nothing in progress; otherwise it refuses by name.
- AC2. On real repositories, with the base merged into the branch on the
  hosted side: the refusal plans the update; a forged fast-forward command
  is refused before it runs; a failed fetch and a dirty tree are refused with
  the branch, files and stash list as they were; through the host the
  refusal offers Fetch and Update, the press fetches, fast-forwards (no
  commit of its own, no hook) and binds the worktree; diverged history is
  refused and the author's commit stays.
- AC3. The Workflow row and This update show Fetch and Update beside a
  refusal the core offers it for, each press dispatches to the host, nothing
  is offered while it runs or beside diverged history, and the drawers still
  fit with it shown.
- AC4. The documentation gate passes with RFC-BPR-0122 and the product
  contract amended; clang-format 22 and clang-tidy pass on the changed files.
