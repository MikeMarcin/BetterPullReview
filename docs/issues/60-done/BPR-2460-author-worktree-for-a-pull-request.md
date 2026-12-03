---
schema: "implement-rfc.card.v1"
id: "BPR-2460"
title: "Author's worktree for a pull request read from GitHub: the row does something, a worktree can be set up from a clone, and a pull request opened from GHES is on GitHub"
status: "Done"
rfcs: []
depends_on: ["BPR-1852", "BPR-2019", "BPR-2021", "BPR-2030", "BPR-2065", "BPR-2182", "BPR-2196"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"feature","mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"96db939d1","reservation":"docs/issues/_reservations/BPR-2460--BPR-2460--815effef7773.json","origin":"owner, 2026-12-01, of Author's Workflow drawer on a draft pull request a remote dev-space agent had opened on a GHES host (no local checkout): \"Choose worktree here doesn't seem to do anything. What I would like to do in this particular case is take this draft PR I had put up from a dev space agent and add a local worktree for it and make some changes [to] it. But I cannot seem to figure out how to do that from the app.\"; and of the same drawer further down: \"It also says it's not on GitHub which makes no sense since I just opened it from my GHES\"","related_rfcs":["RFC-BPR-0112","RFC-BPR-0114","RFC-BPR-0122"],"related":["BPR-2105"],"frontend_design":"frontend-design:frontend-design loaded before the row, the left-drawer ask and the set-up dialog; native palette and fonts, no new visual language; the dialog's one distinctive element is the exact Git commands shown before they run","owner_step":"one frozen look is built and not yet asked (the worktree row, the set-up dialog and the window after set-up); the product-contract section 'A worktree for my pull request' is an amendment the owner has not yet accepted","design_decisions":"BetterPullReview does not clone: Set Up a Worktree… needs a clone the author already has (conservative; a clone needs progress, cancellation of a long transfer and a place for credentials questions). RFC-BPR-0122 (Proposed) says of choosing a worktree 'BPR moves no branch and fetches nothing to make them agree': Choose Existing… keeps that rule exactly; Set Up a Worktree… is the owner's explicit new request and fetches only on that press, into remote-tracking refs, with the clone's hooks off","follow_up":"BPR-2105 (RFC-BPR-0122, Backlog) still owns Address feedback and the Feedback area; its association rule is now implemented here and it can build on core::decide_worktree_choice"}
acceptance: [{"criterion":"AC1: Choose Worktree… did nothing because nothing was behind it; every worktree button now goes somewhere","outcome":"pass","revision":"96db939d1","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_workbench_window_scale_100|application_author_worktree_public_path)$'","detail":"Diagnosis: workbench_window::set_worktree_chooser was called by no composition (the accepted design left 'Revise without a worktree, and the worktree chooser' out of its round), so the button's lambda found an empty function. The setter is gone. The row draws a button only while the core offers it (core::decide_worktree_offer) and the window has a host for its gesture; qt_workbench_window: no button before a host speaks or after it is gone; Choose Existing… opens the folder chooser and sends the folder; every host answer shows (Reading the folder…, the reason, Setting up the worktree…, Open Worktree)."}},{"criterion":"AC2: the core decides the offer, the verdict on a chosen checkout and the set-up commands","outcome":"pass","revision":"96db939d1","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_author_worktree|core_author_mode)$'","detail":"core/author_worktree, no Qt, the pull request on a GHES host throughout: valid(pull_request_checkout) refuses an unread head and a branch that reads as an option; same_hosted_repository is case-blind and tells github.com from a GHES host; relate_heads/relate_counts; decide_worktree_choice accepts the head branch at the pull request's head or ahead, and refuses by name another repository (judged before the branch), a fork with no remote for the base, another branch, a detached head, behind, diverged and a head not among the objects; make_worktree_fetch_command and make_worktree_add_command are exactly '-c core.hooksPath=/dev/null fetch --no-tags --no-recurse-submodules REMOTE +refs/heads/B:refs/remotes/REMOTE/B' and '-c core.hooksPath=/dev/null worktree add [-b B] PATH …', refuse option-like remotes and branches, relative or dotted paths, and name nothing forced; plan_worktree_setup names the folder CLONE-pr-N beside the clone, fetches head and base (one fetch per remote for a fork) and refuses a clone of another repository."}},{"criterion":"AC3: the author's own Git performs the fetch and the worktree add, on scratch repositories, and the new worktree is recorded as the pull request's","outcome":"pass","revision":"96db939d1","evidence":{"kind":"command","command":"ctest --preset dev -R '^author_worktree$'","detail":"tests/workspace_contract/author_worktree_tests.cpp, real repositories in a scratch root, origin named for ghe.example.test and rewritten to a local bare repository: the plan beside the clone or in a chosen folder; a plain folder, a missing folder and the github.com repository of the same name refused; a clone on main refused as other_branch with no ref, branch or file changed and nothing stored; a fetch with an added --tags, an add with an added --force and an add whose folder is not its arguments' are refused before anything runs; set-up leaves the worktree on the pull request's branch at its head, the clone on main, no tag fetched and neither a post-checkout nor a reference-transaction hook run; adoption stores one draft associated with #128 on ghe.example.test targeting main, and choosing again resumes it; a second set-up at the same folder is refused in Git's words; a head the worktree lacks is head_missing, then behind once fetched, never moved; the author's commit on top is ahead and accepted; a clone's own stale branch makes no worktree and is not moved, one at GitHub's is used; author_worktree_host from Choose Existing… (refused with the branch) through plan, Set Up, adoption and another pull request starting clean."}},{"criterion":"AC4: the row, the left-drawer ask and the set-up dialog say the state in plain words and fit the drawer","outcome":"pass","revision":"96db939d1","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_workbench_window_scale_(100|125|200)|qt_drawer_surfaces_fit_scale_(100|125|200))$'","detail":"Row 'Your worktree': 'Not checked out on this Mac' with Set Up a Worktree… and Choose Existing…, 'Reading the folder…', 'Setting up the worktree…', 'Set up on this Mac' with Open Worktree, and under it the one reason a folder was refused ('That checkout is on main. This pull request's branch is agent/search-ranking: check it out there, or set up a worktree for it.'). The dialog names the pull request, its branch and its repository on its own host, shows a plan only for the folders it still holds, shows the two commands exactly before they run, says Setting Up… with Stop while it runs, shows a refusal with Git's own words, and closes on an accepted set-up. qt_drawer_surfaces_fit: Author's Workflow with both buttons and the longest refusal (a long GHES host, branch and an unbroken token in Git's words), and with a worktree set up, at 280 and 760 px in each theme: no sideways range, neither button cut."}},{"criterion":"AC5: a pull request read from GitHub is on GitHub, by number, on any host; it is never offered Create draft pull request","outcome":"pass","revision":"96db939d1","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_author_mode|qt_workbench_window_scale_100|application_author_worktree_public_path)$'","detail":"Diagnosis: not host matching. The Workflow page always showed the local draft's publication area; for a pull request read from GitHub the window has no draft, so it drew that area's empty state ('Not on GitHub', 'Create draft pull request', a disabled 'Check GitHub') under the worktree row, and the workflow picker's 'None is set up…' beside it. That happened on github.com too. core::decide_author_checklist now gives such a pull request its worktree row and an observed 'The (draft) pull request is on GitHub' row, with Drafted false and its number; the publication area and the workflow foot show only when a draft backs the checklist; the headline is 'Draft pull request #N'. application_author_worktree_public_path runs the application on the hand-written GHES 3.18 fixture (ghe.example.invalid) and its github.com twin with the viewer the draft's author: ATTENDED_AUTHOR_WORKTREE_SHOWN:ghe.example.invalid/octo-org/review-repository#17 … headline=Draft pull request #17, and the stage fails if the tab says 'Not on GitHub', offers 'Create draft pull request' or shows the publication area."}},{"criterion":"AC6: the public path: the application's own row and dialog set a worktree up and the window shows it","outcome":"pass","revision":"96db939d1","evidence":{"kind":"command","command":"ctest --preset dev -R '^application_author_worktree_public_path$'","detail":"The tests-on application, offscreen, on the pack-backed conversations-v1 fixture read as the viewer's own draft, with a scratch clone made from the fixture's own pack that has never fetched the pull request's branch (tests/fixtures/author-worktree/make_pull_request_clone.py): the stage presses Set Up a Worktree…, names the clone, prints the dialog's two commands and presses Set Up Worktree; ATTENDED_AUTHOR_WORKTREE_SET_UP reports the new folder, the branch, the pull request, mode=author and publish-steps=on-github; the course then reads the folder: the pull request's branch at its head, the clone still on main, origin's tracking ref the fetched head, and the clone's post-checkout hook not run."}},{"criterion":"AC7: gates","outcome":"pass","revision":"96db939d1","evidence":{"kind":"command","command":"_coding-standard/scripts/format.py <changed C++ files>; _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors --paths <changed src units>; cmake -DBPR_ROOT=. -P cmake/VerifyArchitectureBoundaries.cmake; ctest --preset dev -R '^(architecture_boundaries|architecture_boundary_contract|core_dependency_boundary|core_boundary_contract|core_computation_boundaries|git_protocol_boundary|command_correctness_registry_contract|qualification_case_inventory_contract|test_network_isolation_manifest|application_review_round_trip_composition_contract)$'; python3 scripts/verify_documentation.py --root .","detail":"format.py --dry-run is clean on the 27 changed C++ files (clang-format 22.1.8). tidy.py --warnings-as-errors passes on the 12 changed src units (core author_worktree and author_mode; application author_worktree; installed_author_git; Qt author_worktree_dialog, local_draft_workflow_area, local_draft_parts and workbench_window_author_mode; app local_draft_desktop, github_application, github_public_path_fixture and main). VerifyArchitectureBoundaries passes with its new rules (the author-Git runner names no fetch, worktree, clone or pull itself; the core's commands name nothing forced and keep hooks off, no tags, no submodules). Also passing: core_computation_boundaries, test_network_isolation_manifest, rfc0016_test_inventory, rfc0017_test_inventory, and qt_workbench_window and qt_drawer_surfaces_fit at 100, 125 and 200. Resealed: tests/workbench_case_inventory.json (source_sha256 d4c75de4e03e…, cases unchanged), and in application_review_round_trip_composition_contract.cmake the full github_application.cpp digest (eebafb647f7f…) and the production application manifest digest (6af6311c5299…); that contract passes. verify_documentation.py --root . and tests/scripts/verify_documentation_tests.py pass when run with the main checkout's implement-rfc scripts on PYTHONPATH; the lane's worktree has no MASK-deployed skills, so the ctest rows documentation_structure and documentation_issue_graph_contract could not import board_model there and were not run as rows. core-only: the preset builds, and core_author_mode, core_author_worktree, architecture_boundaries, core_dependency_boundary and core_boundary_contract pass there. Not this card's: application_local_draft_workflow_desktop_public_path fails on the lane at 'no workflow: the built-in steps alone' (it expects two checklist rows; RFC-BPR-0133's Review tour row, bacb26c35 of 2026-12-01, makes three); reasoned from the sources to fail on the base too, not run there."}}]
---

# BPR-2460: Author's worktree for a pull request read from GitHub

## What the owner saw (2026-12-01)

Author's Workflow drawer on their own draft pull request, opened from a GHES
host; a remote dev-space agent had opened it, so no clone on the Mac had its
branch. The drawer read: "Draft pull request"; "Prepare"; "Choose your
worktree, Author works in your worktree" with a **Choose Worktree…** button;
"None is set up. Changes, Description and Tour need none."; then "Not on
GitHub", "Create draft pull request" and a **Check GitHub** button.

- "Choose worktree here doesn't seem to do anything. What I would like to do
  in this particular case is take this draft PR I had put up from a dev space
  agent and add a local worktree for it and make some changes [to] it. But I
  cannot seem to figure out how to do that from the app."
- "It also says it's not on GitHub which makes no sense since I just opened
  it from my GHES".

## Diagnosis

1. **Choose Worktree… was wired to nothing.** `workbench_window` had
   `set_worktree_chooser`, documented "unset, Home's Prepare Pull Request…",
   but no composition ever called it and nothing fell back to Prepare. The
   accepted design (`docs/design/local-draft-workflow-v2`) left "Revise without
   a worktree, and the worktree chooser" out of its round; the button shipped
   without the chooser.
2. **"Not on GitHub" was the local draft's empty publication area**, not a
   host mismatch. Author's Workflow page always showed
   `local_draft_publication_area`; a pull request read from GitHub has no
   local draft, so the area drew its no-draft state. The same happened on
   github.com. The workflow picker's "None is set up…" stood between the two
   and read as if it were about the worktree.

## What changed

- **Core** (`bpr/core/author_worktree.hpp`): the row's offer; the verdict on
  a chosen checkout (repository by its remotes, branch, head relation); the
  folder a new worktree is named; and exactly what the fetch and the
  `worktree add` run. `decide_author_checklist` gives a pull request with no
  draft its worktree row and an observed "is on GitHub" row, its number, and
  `Drafted` false.
- **Host** (`bpr/application/author_worktree.hpp`): `adopt_pull_request_worktree`
  reads a folder as RFC-BPR-0108 reads any worktree and, when the core
  accepts it, records its draft (new or the worktree's own) associated with
  the pull request and targeting its base; `plan_pull_request_worktree`;
  `set_up_pull_request_worktree`; and `author_worktree_host`, which schedules
  them and publishes one projection.
- **Git adapter**: the author-Git runner gains `ref_tip`, `fetch` and
  `add_worktree`. The last two run only the argument vector the core
  rebuilds from the command's own clone, remote, branches and folder, as the
  push already does; `architecture_boundaries` holds the runner to naming no
  fetch, worktree, clone or pull itself, and the core's commands to no force,
  no branch reset, no tags, no submodules and the clone's hooks off.
- **Qt**: the row and the left-drawer ask draw the same state, offer and
  reason; `author_worktree_dialog` is Set Up a Worktree. The publication
  area and the workflow foot show only when a draft backs the checklist.
- **Composition**: `local_draft_desktop` owns the host; `github_application`
  hands it the viewer's own pull request as read (the read's own host).
- **Product contract**: a new section, "A worktree for my pull request".

## Decisions made on the lane

- **No clone.** Set Up a Worktree… needs a clone the author already has.
- **RFC-BPR-0122's rule is kept for Choose Existing…**: nothing is fetched or
  moved. Set Up a Worktree… is the owner's new request: it fetches, on that
  press only, into the remote's own tracking refs.
- **Hooks off for set-up.** Neither the fetch nor the new worktree's checkout
  runs a hook of the clone (`-c core.hooksPath=/dev/null`). The checkout does
  apply the author's own Git configuration, filters included, as their own
  `git worktree add` would.
- **A branch the clone already has** is used only when it is GitHub's or
  ahead of it; behind or diverged is refused and never moved.
- **Set-up is macOS and Linux**, where the author-Git runner is qualified.
  On Windows the row offers Choose Existing… alone.

## Owner steps not yet asked

- A frozen look, built and not yet asked: the worktree row, the set-up
  dialog and the window after a set-up. Root
  `/Users/jaeger/BPR-attended/bpr-2460-author-worktree-v001.5dbpabyt`
  (`python3 /Users/jaeger/BPR-attended/bpr-2460-author-worktree-v001.5dbpabyt/launch.py`),
  frozen from `96db939d1699` with the Fixture agent only; its check reached
  `ATTENDED_PULL_REQUEST_OPENED:author-worktree` and started no real agent.
  It serves `conversations-v1` (bpr-fixtures/conversations#418 on github.com)
  read as the viewer's own draft, because that fixture's commits are real.
  The clone to name in the dialog, made from the fixture's own pack and never
  having fetched the pull request's branch, is
  `/Users/jaeger/BPR-attended/bpr-2460-author-worktree-v001.5dbpabyt/author-worktree/conversations`;
  its `origin` is rewritten to the bare repository beside it, so nothing
  reaches a network. The GHES fixture's commits are synthetic (`2222…`), so
  no real clone can hold its head: a look on it could show the tab but not
  set a worktree up, which is why the look is not on the GHES fixture. GHES
  is covered by the core, contract, Qt and application tests instead.
- The product-contract section is an amendment the owner has not accepted.
- The set-up dialog was not drawn for a self-check on the lane (the row and
  the left-drawer ask were, natively and off screen, in the task scratch
  folder `bpr2460-renders`); the look is the first time it is seen.

## Verification at the final commit

`96db939d1` changes only the look stage's ready line in `main.cpp` and the
manifest pin. The lane's dev tree had been removed to free the shared disk by
then, so at that commit: the application course
(`tests/end_to_end/author_worktree_public_path.py`) was run against the
frozen tests-on build and printed `AUTHOR_WORKTREE_PUBLIC_PATH_OK`; the
composition contract's source pins were run directly and pass (its
application run last passed at `92b89ef6f`); `architecture_boundaries`,
`architecture_boundary_contract` and the documentation gate were run again and
pass. Everything else in the acceptance list was run at `92b89ef6f`.

## Residual risks

- A fetch or a checkout of a very large branch is bounded at ten minutes and
  shows no progress beyond "Setting up the worktree…".
- The author's own credentials answer the fetch. Git's terminal prompt is
  off; a credential helper that opens its own window may still do so.
- `Ready for review` in the look's fixture is not offered: the fixture that
  can change the draft state names another login as the author.
- The composed drawer course (`application_composed_drawer_fit_*`) was not
  given this state; `qt_drawer_surfaces_fit` holds it at 280 and 760 px.
- Seen while drawing the Qt drawer course natively (Cocoa, off screen), and
  not part of this card: a local draft's publisher choice
  (`localDraftWorkflowPublisherExternal`) is 196 px wide where it needs 198
  at a 280 px drawer. The registered offscreen rows pass. Not run on the base.
- Home's row menu and the open pull request's mark match a draft's mark by
  owner, name and number without the host (`workbench_window_github_presentation.cpp`,
  `workbench_window_header_and_queue_settings.cpp`); the worktree row here
  compares the host too. Not changed by this card.
- The contract test's "no hook ran" claim was not checked by mutation
  (removing `core.hooksPath=/dev/null` and seeing it fail).
