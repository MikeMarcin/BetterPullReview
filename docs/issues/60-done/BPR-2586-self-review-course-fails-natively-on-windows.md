---
schema: "implement-rfc.card.v1"
id: "BPR-2586"
title: "Self-review course fails natively on Windows"
status: "Done"
rfcs: ["RFC-BPR-0115"]
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2586--BPR-2586--e448eabf22c6.json", "origin": "BPR-2580 measurement on the Windows station, 2026-12-08"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "cc17b8b61", "evidence": {"kind": "command", "detail": "Cause: a change run records the worktree through the author's Git, which runs on POSIX only (installed_author_git.cpp refuses unavailable elsewhere); on the Windows station the course's diagnostic printed 'CHANGE_RUN runs=1 active=1 stage=idle failure=The worktree could not be read, so nothing ran.' Fix (course): on Windows it checks the Fix runs nothing and ends skipped, as BPR-2215's author-state course does."}}, {"criterion": "AC2", "outcome": "pass", "revision": "cc17b8b61", "evidence": {"kind": "command", "detail": "Windows station, windows-qualification-release (Release), Interactive Limited: ctest -R ^application_local_draft_self_review_desktop_public_path$ passed 3 of 3 (skipped at Fix); run_test_suite.py --profile comprehensive --jobs 4: the row passed and test_network_isolation_manifest passed (5 unrelated failures recorded on the card); contained behind better_pull_review_network_sandbox.exe: child exit 3 'FAILED: fixture git command', pin fixture-git-command-failed kept in scripts/verify_test_network_isolation.py. macOS ctest --preset dev: passed (the whole course)."}}]
---

# BPR-2586: Self-review course fails natively on Windows

## Finding

`application_local_draft_self_review_desktop_public_path` (BPR-2069) fails
run directly on the Windows station (Release, exit 8) at "FAILED: AC01: a
change run, briefed with the Local comment"; run contained it stops earlier
at "FAILED: fixture git command". Evidence: `C:\bpr-winev\a49\evidence\`
on JaegAW.

## Acceptance

- The cause is found and fixed (product or course).
- The row passes directly and in a full Windows Release suite, and its
  contained observation is pinned in `scripts/verify_test_network_isolation.py`.

## Cause

The course's own assumption, not a product defect. Fix on a Local comment
starts a change run, and a change run first records the worktree through the
author's Git (`local_draft_change_host::record`: status, branches and tags).
The author's Git runs on POSIX only: `installed_author_git.cpp` refuses
`unavailable` everywhere else, and RFC-BPR-0114 keeps the runner qualified per
platform ([[BPR-2067]]: macOS and Linux). So on Windows the Fix reached no
agent; the change host settled with "The worktree could not be read, so
nothing ran." and the course failed at AC01. A diagnostic added to the
course named it on the station:
`CHANGE_RUN runs=1 active=1 stage=idle failure=The worktree could not be read, so nothing ran.`

The contained failure is earlier and unrelated: behind the AppContainer
launcher the course's fixture Git cannot build its scratch repository
("FAILED: fixture git command"), as its siblings'.

## Fix

The course, as [[BPR-2215]] did for the author-state course: on Windows it
checks that the Fix runs nothing (no agent run, the change host idle with
that failure, no Fix recorded on the comment) and ends with
`local-draft-self-review-desktop-public-path:skipped (the author's Git runs on
POSIX only; the course ran up to Fix on a Local comment)`. Check the fix waits
for a Fix and a finding card's Fix is the same change run, so the rest stays
POSIX's. The row's pass expression accepts `pass|skipped`, like its sibling.
The `CHANGE_RUN` line stays as the course's diagnostic when a Fix reaches no
agent. The contained pin keeps `fixture-git-command-failed`, its comment
updated with this measurement.

## Evidence (2026-12-08)

Station JaegAW (`ssh aito-main-win`), Windows 11 x64, `windows-dev` built as
`windows-qualification-release` (Release), run from an Interactive Limited
scheduled task. Source: this card's course change on `cc17b8b61`; the
commit adds only the pin's comment and this card after that.

| Check | Result |
|---|---|
| The row directly, before the fix, with the diagnostic | failed at AC01; `CHANGE_RUN ... stage=idle failure=The worktree could not be read, so nothing ran.` |
| The row directly, after the fix, three runs | passed each time (2.4–4.4 s), `...:skipped (the author's Git runs on POSIX only; the course ran up to Fix on a Local comment)` |
| The row behind `better_pull_review_network_sandbox.exe` (its configured command, environment and working directory) | child exit 3, "FAILED: fixture git command": pin `fixture-git-command-failed` unchanged |
| Full suite: `run_test_suite.py --preset windows-qualification-release --profile comprehensive --jobs 4` (89.8 min, 1129 rows) | the row passed (2.6 s); `test_network_isolation_manifest` passed; 5 unrelated rows failed (below) |
| macOS, `ctest --preset dev -R ^application_local_draft_self_review_desktop_public_path$` | passed, `...:pass` (the whole course) |

The full suite's other failures, none touching this course:
`qt_workbench_agent_send_refusal` ("run without accent: localDraftNoteFix,
localDraftNoteCheck"; fails on macOS at the same base too),
`application_file_open_while_loading_failure_public_path` (state wait expired),
`application_enhance_comment_note_public_path`,
`application_large_review_launch` (1020.8 ms over a 1000 ms limit) and
`application_large_review_responsiveness`.

Logs: `C:\bpr-winev\a2586\evidence\` (`row1`, `row2`, `contained2` with
`receipt.json`, `suite4-out`).
