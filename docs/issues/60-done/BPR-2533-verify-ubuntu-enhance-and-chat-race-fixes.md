---
schema: "implement-rfc.card.v1"
id: "BPR-2533"
title: "Verify the enhance-note and continued-chat race fixes in the next Ubuntu qualification"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["linux"]
metadata: {"kind":"verification","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)","related_cards":["BPR-2534"],"needs":"an Ubuntu Release qualification at or after 3c297603f"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"7ee90ae47","evidence":{"kind":"command","detail":"Ubuntu 26.04 WSL2 guest (i9-10900KF), qualification-release (Release, tests on), beside five yes burners: 20 iterations of ctest -R '^(application_enhance_comment_note_public_path|application_agent_chat_continued_contract|application_agent_chat_subject_contract)$' -j3, 20 of 20 each (enhance mean 7.8 s, continued 7.1 s, subject 7.3 s; one-minute load 6.4 to 10.0). No workspace_cleanup failure. One pass of every application_agent_chat_* row, enhance, application_review_round_trip_composition_contract and the three architecture_boundar* rows: 20 of 20. Logs: ~/bpr-lq-a9e6/runs/bpr2533d and head-once on the station."}}]
---

# BPR-2533: Verify the enhance-note and continued-chat race fixes in the next Ubuntu qualification

## Finding

In the build 151 Ubuntu Release qualification (WSL,
`/mnt/d/BetterPullReview-release-v055/wsl151-qualify-release/`, 2026-12-07)
`application_enhance_comment_note_public_path` and
`application_agent_chat_continued_contract` failed on test races. Both are
fixed on `main` in `3c297603f` ("Wait for Enhance and a settled comparison
before the courses act on them"), which is not in 19acbfd0c.

Carded although the fix has landed, because the owner accepted the release on
condition every failure is carded and the fix is not yet seen on Ubuntu.

## Acceptance

- AC1. The next Ubuntu Release qualification at or after `3c297603f` passes both
  courses; record the build and log path here and move the card to Done.

## macOS evidence (2026-12-07, at b18714f69)

Everything an agent can do from the Mac is done. None of it is Ubuntu
evidence, and the card stays open until that run exists.

- `3c297603f` is an ancestor of `main` at `b18714f69`.
- Build: `cmake --preset qualification-release` (Release, tests on), the four
  course targets only, macOS 26.6.2 arm64, offscreen.
- `ctest -R "^(application_enhance_comment_note_public_path|application_agent_chat_continued_contract)$"`:
  2 of 2 passed.
- Stress, each run the test's own command line under
  `scripts/run_network_isolated_test.py` with the ctest environment:

  | Course | Load | Passed |
  |---|---|---|
  | enhance | 12 at once, 120 runs | 120/120 |
  | continued | 12 at once, 120 runs | 120/120 |
  | enhance and continued together | 16 + 16 at once, 128 runs each | continued 128/128, enhance 117/128 |

- The 11 enhance failures are all [[BPR-2534]], not this card's races: each
  logs `agent.workspace.failed … action=workspace_cleanup
  failure=cleanup_failed`, after which the host never turns quiescent
  (`enhance notice: launched=N quiescent=0 running=0 enabled=1`). They hit
  various presses ("the comment's Enhance runs the writing agent once",
  "Enhance on a selection", "the Local comment's Enhance runs"). No passing
  run logged a workspace failure.
- Neither fixed race recurred in 248 enhance and 248 continued runs: no press
  found Enhance disabled (`enabled=0`), and no `late-review` or
  `late-review-comparison` failure.
- Read the shared code for a further race of the same kind. The drawer field
  replaces its text only when the presented body differs
  (`open_thread_card::present_draft`), so the selection the course sets after
  Undo survives the field becoming writable again, and `press` waits for
  that. The continued course's late Review now waits on the same settled
  comparison as head-move-send. Nothing found to change.

## Remaining (before the Ubuntu run)

- The Ubuntu Release qualification itself (WSL, Release, tests on) at or
  after `3c297603f`, with both courses passing. Record its build number and
  log path here, then move the card to Done.
- On Ubuntu a [[BPR-2534]] workspace-cleanup failure in the enhance course
  is that card's failure, not this one's. Classify it by its
  `agent.workspace.failed … workspace_cleanup` line before counting it
  against this card.

## Ubuntu run (2026-12-07)

Station: the Windows 11 PC's Ubuntu 26.04 LTS WSL2 guest (owner,
2026-12-07: "Windows, WSL Ubuntu, Intel Mac should all be reachable from
ssh"), i9-10900KF, 20 logical CPUs, GCC 15.2.0, `cmake --preset
qualification-release` (Release, tests on). Every run is
`ctest -R '^(application_enhance_comment_note_public_path|application_agent_chat_continued_contract)$' -j2`
beside five `yes` burners. Logs are in `~/bpr-lq-a9e6/runs/` on the station.

| Revision | Iterations | enhance | continued |
|---|---|---|---|
| `0ab3df682` (`bpr2533`, stopped) | 5 | 4 of 4 | 0 of 5 |
| `d136cb19d` (`bpr2533b`, stopped) | 9 | 9 of 9 | 4 of 8 |
| `d8c5c72ac` (`bpr2533c`, before the rebase) | 20 | 20 of 20 | 20 of 20 |
| `7ee90ae47` (`bpr2533d`, with subject) | 20 | **20 of 20** | **20 of 20** |

Enhance never failed, and no run logged a [[BPR-2534]] `workspace_cleanup`
failure.

### The continued course's third race

The races `3c297603f` fixed did not recur. Continued failed on a different
one, at `late-review failed=comparison … file-selected=false`. It failed
whenever the chosen file had no document tab when the head moved, and passed
whenever it had one. A temporary diagnostic showed both outcomes: tab=1
passed, tab=0 failed. A head move clears the workbench selection
(`workbench_application_host.cpp`). Only the active tab brings the file back
when Review is chosen.

`d136cb19d` made the course wait for the tab before it moves the head. The
course then failed at `continued-tab … file-selected=true tab-pending=false
tab-recorded=false`: the file was open, but no tab was ever made.

The cause is the reported-file path:

- The course clicks the first file once the files drawer has a row, and that
  row can still be a *reported* file ([[BPR-2180]]).
- A reported file opens through the host's pending open ([[BPR-2191]]:
  `open_when_listed`, then `open_pending`).
- That path selects the file but skips the step a listed file's click takes:
  `dispatch_workbench_intent`'s `open_in_active_tab_intent` when no tab is
  active.
- In Overview, `observe_tab_changes` opens no tab either.

So a file a reviewer clicked while the pull request was still loading opened
with no tab, and a push then lost it. macOS behaves the same whenever the
click lands that early.

Fix, `b8f62d2cf` (product; built and run as `d8c5c72ac` before this branch's
last rebase onto `main`):

- When the workbench publishes a pending open as opened, the app posts
  `open_first_tab`. That is the listed click's step, factored out of
  `dispatch_workbench_intent` (`window_workbench.cpp`,
  `window_navigation.cpp`, `window_composition.hpp`).
- The course's tab wait now also notes `file-selections` and
  `pending-opens-opened`, so a later miss says which open chose the file.
- The production app manifest pin is resealed.

One pass at `d8c5c72ac` covered `application_review_round_trip_composition_contract`,
the three `architecture_boundar*` rows and every `application_agent_chat_*`
row (`~/bpr-lq-a9e6/runs/fix-once`). All passed but
`application_agent_chat_subject_contract`, whose first send was refused with
"Saved conversation is still loading. No question was sent." The course had
waited for Send to be enabled, not for the saved conversation. `5b95fa5ec`
makes it also wait for the Ask button's `conversationLoading` to clear, as
the invocation courses do.

`7ee90ae47` is `5b95fa5ec` before this branch was rebased onto `f561690aa`.
At `7ee90ae47` one pass of every `application_agent_chat_*` row, enhance,
the composition contract and the three boundary rows passed 20 of 20
(`head-once`). Twenty loaded iterations of enhance, continued and subject
together (`-j3`, five burners, load 6.4 to 10.0) passed 20 of 20 each
(`bpr2533d`).
