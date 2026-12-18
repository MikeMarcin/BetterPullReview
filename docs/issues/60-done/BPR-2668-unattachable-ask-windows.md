---
schema: "implement-rfc.card.v1"
id: "BPR-2668"
title: "0.6.0 build 178 Windows: Place nearby never comes for a far comment written while the agent's setup is still checking"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["macos", "windows", "linux"]
metadata: {"kind":"defect","found_by":"0.6.0 release build 178 (09893c446), windows-x64 Release qualification","related_cards":["BPR-2657","BPR-2660","BPR-2667","BPR-2532","BPR-2177","BPR-2261"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"With the relaunch's workspace pass not restored and its workspace check held running for 12 s (local-only knobs, not committed), the build 178 product fails the course at 'far from a change, Ask the agent is offered' after 50 s with the setup ready and the warning offering only Post on file; with the fix it passes twice."}},{"criterion":"AC2","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"The course now writes the far comment while the agent's setup is open and presses Check it works after. Against the unfixed product it fails at the same wait in 50.6 s with readiness=ready step=ready and the warning offering only Post; with the fix it passes."}},{"criterion":"AC3","outcome":"pass","revision":"this branch","evidence":{"kind":"command","detail":"macOS dev preset: application_unattachable_comment_public_path passes 12 of 12 (5 idle, 5 beside 24 CPU-bound processes on 14 cores, 2 with BPR_TEST_JITTER_SEED 11 and 23); application_commit_filter_public_path, application_review_round_trip_composition_contract (resealed digest 040d9c81…), application_composition_source_contract, test_waits_contract and coding-format-check pass."}},{"criterion":"AC4","outcome":"pending","revision":"next 0.6.0 qualification","evidence":{"kind":"command","detail":"Windows Release suite containing this branch."}}]
---

# BPR-2668: Place nearby withheld after a relaunch's own Check

## Finding

0.6.0 build 178 (`09893c446`) failed
`application_unattachable_comment_public_path` on Windows Release after
53.5 s with only `far from a change, Ask the agent is offered`: the wait
after the course writes a comment on head line 86 of review.cpp, far from
every hunk, for the warning's Place nearby. The course had already passed
the near-line warning, its Move and the review join, so GitHub's diff was
read and the warning drew. Only the agent's action was missing.

## Cause

The window decides the warning's actions once, when the comment's line is
placed (`whole_diff_presentation`, and `present_review_comment_holds` for
a comment held in the review). Place nearby (`ask_agent`) is offered only
when `agent_ready_now()` holds at that moment. Nothing decided the warning
again when the Agent tab's readiness changed: the window's readiness
observer updated the Tour tab, Explain this file and Suggest the change,
but not the comment placement the application decides. A comment written
while the agent was not ready kept a warning without Place nearby until
another line was chosen.

The course reaches that state on a slow first launch. Its first launch is
a Fixture agent session ([[BPR-2177]]): once the review opens, the session
runs its own Check, and a passed workspace check is kept by key and
restored on relaunch ([[BPR-2261]]). When the first launch shuts down
before that check passes, nothing is kept. On the relaunch both rows are
`not_run` at the setup's Check step, which the core counts as finished,
so `e2e::finish_agent_setup` ([[BPR-2660]]) returns at once. The session's
own Check then starts and runs through the Move and review steps. If the
far comment is written before it passes, the warning is decided without
the agent, and the Check passing later changes nothing on screen.

On macOS the first launch's check passes before shutdown (traced:
`first shutdown: step=ready agent_check=passed workspace_check=passed`),
the relaunch restores the workspace pass and runs no Check of its own,
and the course passed beside 24 CPU-bound processes. With the restore
skipped and the relaunch's workspace check held running for 12 s by two
local-only knobs, the build 178 product failed exactly as Windows did,
after 50 s, with the setup `ready` when the wait ended and the warning
offering only Post on file.

Ruled out: GitHub's diff not being read (the near warning and the far
warning's Post on file both drew), [[BPR-2657]]'s settle race and
[[BPR-2667]]'s handoff deferral (both earlier in the course and passing).

## Change

- `window_unattachable_comment.cpp`: `observe_placement_agent_readiness`
  keeps the readiness the placements were last decided with and, when
  `agent_ready_now()` changes, decides the drawer's warning and the
  review's holds again (`present_filtered_comment`,
  `present_review_comment_holds`). `window_quick_ask.cpp` calls it from the
  Agent tab's availability observer, which the tab calls on every
  refresh, where readiness changes are told. Place nearby now comes and
  goes with the agent's setup rather than with the next line chosen.
- `unattachable_comment_public_path.cpp`: the far comment is written with
  the agent's setup open, so the agent is not ready whatever the first
  launch kept. The course then presses Check it works (or lets a Check the
  session began end the setup), finishes the setup through
  `e2e::finish_agent_setup`, returns to the drawer and waits for Place
  nearby. Both Place nearby waits report the setup's rows and what the
  warning offered when they end. The assertion is unchanged.
- `application_review_round_trip_composition_contract.cmake`: the app
  source digest is resealed for the two application files.
