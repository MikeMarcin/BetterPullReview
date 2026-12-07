---
schema: "implement-rfc.card.v1"
id: "BPR-2533"
title: "Verify the enhance-note and continued-chat race fixes in the next Ubuntu qualification"
status: "Blocked"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["linux"]
blocked_by: "next-ubuntu-release-qualification"
metadata: {"kind":"verification","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)","related_cards":["BPR-2534"],"needs":"an Ubuntu Release qualification at or after 3c297603f"}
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

- The next Ubuntu Release qualification at or after `3c297603f` passes both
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

## Remaining

- The Ubuntu Release qualification itself (WSL, Release, tests on) at or
  after `3c297603f`, with both courses passing. Record its build number and
  log path here, then move the card to Done.
- On Ubuntu a [[BPR-2534]] workspace-cleanup failure in the enhance course
  is that card's failure, not this one's. Classify it by its
  `agent.workspace.failed … workspace_cleanup` line before counting it
  against this card.
