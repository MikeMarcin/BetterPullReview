# local-draft-authoring-v1: BPR-2068 checkpoint (2026-12-08)

RFC-BPR-0115, milestone `agent-fixes`. Lane
`worktree-agent-afaac3bc670d27a3c`, based on local `main` at `946476f73`.
Nothing pushed or merged.

## Commits

| Commit | What |
|---|---|
| `1d66596e1`, `0c47d4454`, `9d0a55446` | BPR-2068 Ready, claimed; RFC-BPR-0115 In Progress |
| `e3d52eed9` | Change runs, the Edits this worktree grant, Keep and Revert, the ref report, exclusions; RFC-BPR-0104 amendment; app manifest pin resealed. Product candidate |
| `62f7ef7ab` | BPR-2068 Done (AC01-AC04, AC11 pass at `e3d52eed9`) |
| `c136c79a5` | BPR-2069 Ready |

Card moves to mirror on `main`: BPR-2068 `30-in-progress` to `60-done`;
BPR-2069 `10-backlog` to `20-ready`. `NEXT_ID` and `_reservations` unchanged.

## Verification at `e3d52eed9`

Full `dev` tree built. Passing: `core_local_draft_change_run`,
`local_draft_change_run`, `qt_local_change_card`,
`qt_tour_side_chat_width_scale_{100,125,200}`, `application_agent_launch`,
`application_agent_launch_policy`, `application_agent_launch_equivalence`,
`application_agent_invocation_host`, the `core_local_*`, `local_*`,
`author_worktree`, `qt_local_draft_window`, `qt_drawer_surfaces_fit_*` and
seven `application_local_draft_*_public_path` rows (32 in all),
`architecture_boundaries`, `architecture_boundary_contract`,
`core_boundary_contract`, `test_waits_contract`,
`application_review_round_trip_composition_contract`, `coding-format-check`,
and the documentation gate.

Failing before this work, not touched here: `test_network_isolation_manifest`
(`application_check_failure_public_path` has no `WINDOWS_UNCONTAINED_TESTS`
entry, from BPR-2080) and clang-tidy's
`performance-unnecessary-copy-initialization` at `tour_side_chat.cpp:1008`
(from `5c00be457`).

## Open obligations

- No public-path course composes a change run through the app yet: the
  fixture agent has no change-run mode. BPR-2070 needs one for its history
  runs and for the AC12 look; add the course then, and run it once under
  `--profile hostile` before merge.
- A change run passes no scratch folder (RFC-BPR-0115: "plus its scratch
  folder when that is on"). The closeout judges whether that matters.
- The pack's proposals P03, P04, P07, P09, P10 and P11 are still unconfirmed
  by the owner.

## Next action

Claim BPR-2069 (self-review prompt `local-draft.self-review` as a new
writing hook with its schema step, Keep local / Keep all local on a local
draft's finding cards, Fix on a Local comment and a finding card through
`local_draft_change_host` with `change_run_kind::fix_note` and `fix_finding`,
and Check the fix through `evaluate_proposed_fix`). BPR-2070 waits on
BPR-2066 (parked on human review). BPR-2071 closes the RFC after both.
