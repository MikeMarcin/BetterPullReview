# local-draft-authoring-v1: BPR-2069 checkpoint (2026-12-08)

RFC-BPR-0115, milestone `agent-fixes`. Lane
`worktree-agent-a64bf86d21df6c09f`, rebased onto local `main` at `e9ba77d4f`
(the app manifest pin recomputed there). Nothing pushed or merged.

## Commits

| Commit | What |
|---|---|
| `10dc3cfa1` | `application_check_failure_public_path` pinned unmeasured in `WINDOWS_UNCONTAINED_TESTS` (noted on BPR-2580); clang-tidy's copy at `tour_side_chat.cpp:1008` taken by reference |
| `c8660b97a` | BPR-2069 claimed |
| `f37d0c345` | Review my change, the Self-review prompt (schema 42), Keep local and Keep all local, Fix on a finding card and a Local comment, Check the fix, Resolve; the public-path course; app manifest pin resealed. Product candidate |
| this commit | BPR-2069 Done (AC01, AC05, AC06, AC13 pass at `f37d0c345`) |

Card moves to mirror on `main`: BPR-2069 `20-ready` to `30-in-progress` to
`60-done`. `NEXT_ID` and `_reservations` unchanged.

## Verification at `f37d0c345`

See the card's verification section, run before the rebase at the same
content (`0874ec256`, now `f37d0c345`). The new public-path course passed once
under jitter seed 2069, time scale 3, two contenders and a 125% font. After the
rebase the full `dev` tree was rebuilt and 50 rows passed again: every
`core_local_*`, `local_*`, `qt_local_*` and `application_local_draft_*` row,
`qt_tour_side_chat_width_scale_*`, `qt_settings_window*`,
`qt_drawer_surfaces_fit_scale_*`, `application_agent_launch*`,
`application_writing_delivery`, `sqlite_workbench_settings_storage`,
`sqlite_agent_configuration_storage`, `core_check_failure`,
`test_network_isolation_manifest`, `architecture_boundaries`,
`test_waits_contract` and `application_review_round_trip_composition_contract`;
then `qt_agent_configuration_dialogs` and `core_prompt_results`.
`application_profile_tour_handoff_public_path`, whose hook list gained
`local-self-review`, is not registered in this tree and was not run.

## Open obligations

- `application_local_draft_self_review_desktop_public_path` and
  `application_check_failure_public_path` are pinned unmeasured on Windows;
  BPR-2580 measures them on the station.
- Keep local and Undo each write once the store answers; two presses quicker
  than the store's write would find the draft moved and the second does
  nothing (the card then shows kept until its next refresh). No course
  exercises that race.
- The owner's look of the milestone's surfaces is BPR-2070's AC12.
- The pack's proposals P03, P04, P07, P09, P10 and P11 are still unconfirmed
  by the owner.

## Next action

BPR-2070 (history runs and the AC12 look) waits on BPR-2066, parked on human
review. BPR-2071 closes RFC-BPR-0115 after it.
