---
schema: "implement-rfc.card.v1"
id: "BPR-2510"
title: "Author finds the pull request's clone the way agent setup does, uses a worktree already on it, and never sets up a second"
status: "Done"
rfcs: []
depends_on: ["BPR-2460", "BPR-1750", "BPR-1856"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2510--BPR-2510--7efca2efda74.json","kind":"feature","origin":"owner, 2026-12-04: \"How come the author mode is not as smart at finding the right work tree as the agent setup?\"","related":["BPR-2460","BPR-1750","BPR-1856"],"related_rfcs":["RFC-BPR-0092"],"frontend_design":"frontend-design:frontend-design loaded before the row, the left-drawer ask and the dialog; native palette and fonts, no new visual language; the one new element is the list of found worktrees with Use This Worktree","owner_step":"none: the owner waived looks for this card","design_decisions":"Discovery is one application function shared with agent setup (application::locate_repository_clones: the linked clone first, then the clone-folder scan and core::match_clones). Worktrees are listed through the author's own Git (worktree list --porcelain, for-each-ref upstreams), whose arguments are the core's; the workspace adapter still runs no Git. The core selects: head branch or a branch of any name tracking it, else a branch at the head commit; several give an ambiguity the author resolves. A fork's pull request is fetched from the base remote as refs/pull/N/head with --no-track."}
acceptance: [{"criterion":"AC1: one clone lookup for agent setup and Author","outcome":"pass","evidence":{"kind":"command","command":"ctest --preset dev -R '^(author_worktree|application_clone_link_host)$'","detail":"application::locate_repository_clones (clone_link_host.hpp) is the linked clone when it still serves, then the scan and core::match_clones; clone_link_host's verify and link_for call the same recheck_link and link_for_repository. src/app composes DraftDesktop->set_clone_lookup from CloneLinks' own projection, and present_clone_links tells Author when links or folders change."},"revision":"38b4f0c74"},{"criterion":"AC2: the core picks the worktree deterministically","outcome":"pass","evidence":{"kind":"command","command":"ctest --preset dev -R '^core_author_worktree$'","detail":"parse_worktree_list and parse_branch_upstreams; select_pull_request_worktree: head branch, a renamed branch tracking the head ref, the head commit only when no branch match, ambiguity across worktrees or clones, none, bare/detached/prunable skipped, a branch tracking something else or named as the base not taken; decide_worktree_choice accepts the renamed tracking branch, refuses one tracking another branch; a fork clone with the base remote alone plans refs/pull/N/head and --no-track."},"revision":"38b4f0c74"},{"criterion":"AC3: real repositories and worktrees","outcome":"pass","evidence":{"kind":"command","command":"ctest --preset dev -R '^author_worktree$'","detail":"tests/workspace_contract/author_worktree_tests.cpp: a renamed tracking worktree found and adopted with its own branch and the head's name kept for push; at-head ranking; ambiguity; prunable skipped; a fork's base-only clone fetches refs/pull/140/head and adds a worktree with no upstream guessed; author_worktree_host discovers in clone folders, prefers the linked clone and falls back from a broken link, plans Existing instead of a set-up, adopts the chosen worktree."},"revision":"38b4f0c74"},{"criterion":"AC4: a remembered worktree is rechecked before it is reopened","outcome":"pass","evidence":{"kind":"command","command":"ctest --preset dev -R '^author_worktree$'","detail":"recheck_associated_worktree: in place, on another branch (stale other_branch, found branch named), folder gone (stale missing); the host publishes Stale and looks again."},"revision":"38b4f0c74"},{"criterion":"AC5: the row, the ask and the dialog","outcome":"pass","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_workbench_window_scale_100$'","detail":"Looking in your clones…; Use Found Worktree… in place of Set Up, in the row and the ask; Checked out at PATH; the dialog opens pre-filled on the found clone, asks its plan, says how it was found, lists the worktree with its basis and offers Use This Worktree with no set-up; two candidates wait for the author's choice; another clone restores the set-up; the stale notice in the row and the ask."},"revision":"38b4f0c74"},{"criterion":"AC6: the public path","outcome":"pass","evidence":{"kind":"command","command":"ctest --preset dev -R '^application_author_worktree_public_path$'","detail":"conversations-v1 with a clone made from its committed pack and a worktree on my-review tracking the pull request's branch: given only the clone folder, the row prints ATTENDED_AUTHOR_WORKTREE_FOUND ... basis=tracking_branch ... set-up=0, the dialog says Found in your clone folders, Use This Worktree shows the worktree's draft on branch my-review, and no second worktree exists."},"revision":"38b4f0c74"}]
---

# BPR-2510: Author finds the worktree the way agent setup finds the clone

## What the owner asked (2026-12-04)

"How come the author mode is not as smart at finding the right work tree as
the agent setup?"

Agent setup found the repository's clone itself: the clone linked for the
agent's review, otherwise the clone folders in Settings matched by remote.
Author's worktree row found nothing: it asked for a folder or a clone every
time, accepted only a branch named exactly as the pull request's head,
refused a fork's pull request unless the clone had the fork as a remote, and
reopened a remembered worktree without checking it was still there.

## What changed

- **Shared lookup** (`application/clone_link_host`): `locate_repository_clones`,
  `recheck_link` and `link_for_repository`; agent setup and Author call them.
- **Core** (`core/author_worktree`): the listing parsers, the worktree
  selection (head branch, a branch tracking it under any name, else the head
  commit; ambiguity reported), branch tracking in the verdict, a fork's
  `refs/pull/N/head` fetch and `--no-track` add, `UseFound` in the offer, and
  `worktree_list_arguments`. `core/local_draft` gains
  `associate_renamed_draft`; `core/local_changes` pushes a renamed branch to
  the pull request's head name.
- **Author's Git**: `list_worktrees` and `branch_upstreams`, reads only.
- **Host** (`application/author_worktree`): per pull request discovery,
  `Existing` in the plan, `recheck_associated_worktree` and the `Stale`
  notice.
- **Qt**: Use Found Worktree… in the row and the ask; the dialog's found
  line, worktree list and Use This Worktree; behind and diverged refusals
  name where the branch is checked out.
- **Public path**: `--author-clone-folder` (tests-on) and a third course in
  `tests/end_to_end/author_worktree_public_path.py`.

## Open questions

- A fork's pull request is still pushed to the base remote's URL, as before.
- A detached worktree at the head commit is not offered.
- Discovery waits for the clone links to load; before that the row shows the
  set-up as before.

## Verification on the lane

- Pass: `core_local_draft`, `core_local_changes`, `core_author_worktree`,
  `application_clone_link_host`, `local_draft`, `local_changes`,
  `author_worktree`, `application_author_worktree_public_path`,
  `qt_workbench_window_scale_100`, `architecture_boundaries` (the runner's
  pins follow the new command arguments; listing worktrees is
  `core::worktree_list_arguments`), `architecture_boundary_contract`,
  `core_dependency_boundary`, `core_boundary_contract`,
  `core_computation_boundaries`, `command_correctness_registry_contract`,
  `qualification_case_inventory_contract` and
  `application_review_round_trip_composition_contract`.
- Resealed: `tests/workbench_case_inventory.json` source digest (cases
  unchanged) and the production application manifest digest in
  `application_review_round_trip_composition_contract.cmake`.
- `format.py --dry-run` is clean on the 30 changed C++ files; `tidy.py
  --warnings-as-errors` passes on the 15 changed source units.
- After rebasing onto main `79bfbeb4c`, also passing:
  `application_local_draft_*_public_path` (all seven), `qt_local_draft_window`,
  and `rfc0016_test_inventory` and `test_network_isolation_manifest` once the
  `gh_cli_git_smart_transport` test executable is built (they fail only when it
  is not built).
- Not run on the lane: the documentation gate, which needs the MASK-deployed
  `board_model` the worktree does not have.
