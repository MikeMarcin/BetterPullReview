---
schema: "implement-rfc.card.v1"
id: "BPR-2603"
title: "The author's own Git runs on Windows"
status: "Parked"
rfcs: ["RFC-BPR-0114", "RFC-BPR-0115"]
depends_on: []
priority: "P2"
platforms: ["win"]
parked_on: "human-review"
metadata: {"reservation":"docs/issues/_reservations/BPR-2603--BPR-2603--800fe43a34ca.json","kind":"feature","found_by":"owner asked why author Git is hidden on Windows, 2026-12-09","related_cards":["BPR-2588","BPR-2602","BPR-2460"],"milestone_plan":{"id":"bpr-2603-windows-author-git","path":"docs/rfcs/plans/bpr-2603-windows-author-git/milestone-plan.json"}}
acceptance: [{"criterion": "AC1. installed_author_git launches Git on Windows with the review runner's handle restriction and job object, shared rather than copied, no console window, author's environment intact", "outcome": "pass", "revision": "504887685", "evidence": {"kind": "command", "path": "tests/workspace_contract/local_changes_tests.cpp", "detail": "Windows station (JaegAW, MSVC Debug, source bd8178732, same tree): local_changes' windows-launch row passes. A handle the test opens as inheritable is not inherited by Git or its hook. Stopping a commit whose pre-commit hook sleeps ends the whole tree through the job: the hook's held file then opens exclusively, and the file the hook writes after its sleep never appears. The job is src/platform/include/bpr/platform/windows_kill_on_close_job.hpp, which both runners use. git_process_contract passes on Windows and macOS after the move. The launch uses CREATE_NO_WINDOW and CREATE_NEW_PROCESS_GROUP and builds the environment as on POSIX. architecture_boundaries pins the shape of the author runner's Windows launch and of the platform job."}}, {"criterion": "AC2. The author worktree file port works on Windows: no-follow walk refusing reparse points and hard links, compare-then-replace, sharing retry, Windows path rules", "outcome": "pass", "revision": "504887685", "evidence": {"kind": "command", "path": "tests/workspace_contract/local_changes_tests.cpp", "detail": "Windows station, windows-worktree-files row. Junctions are refused for read, write and create, and as the path itself. A hard-linked file is not regular and is neither replaced nor removed. CON, aux.c, com1.txt, a:b, backslashes, a trailing dot or space, drive paths and ../ paths are all outside. A path past MAX_PATH is created, read, written and removed. A non-ASCII name with CRLF bytes is compared on its worktree bytes. Replace uses MoveFileExW inside retry_while_held. The sharing retry has no Windows row of its own: a held-file row needed a fixed sleep, which verify_test_waits refuses."}}, {"criterion": "AC3. author_git_qualified is true on Windows; Commit, Push, change runs and Update from target appear there; RFC-BPR-0114/0115 and the product contract updated", "outcome": "pass", "revision": "504887685", "evidence": {"kind": "observation", "path": "src/app/src/local_draft_desktop.cpp", "detail": "author_git_qualified = true. RFC-BPR-0114, RFC-BPR-0115, docs/architecture/product-contract.md and BPR-2588's note are updated. The _WIN32 branches of both local-draft desktop public paths are removed: they check the controls on Windows as on macOS, and pass on the station."}}, {"criterion": "AC4. Author worktree, change-run and local-changes contract tests and both local-draft desktop public paths pass on the Windows station", "outcome": "pass", "revision": "504887685", "evidence": {"kind": "command", "detail": "Windows station, ctest --preset windows-dev -j 1 over SSH at bd8178732, 9 of 9 pass: core_author_worktree, author_worktree, local_draft_change_run, local_changes, git_process_contract, application_author_worktree_public_path, application_local_draft_desktop_public_path, application_local_draft_author_desktop_public_path and application_local_draft_self_review_desktop_public_path. The four rows that run Git are registered WINDOWS_UNCONTAINED: run contained over SSH, they fail DLL initialization before main. scripts/verify_test_network_isolation.py pins them. macOS dev passes the same rows, plus architecture_boundaries, application_review_round_trip_composition_contract and test_network_isolation_structure_contract."}}, {"criterion": "AC5. Live course from Windows on BPR-Test: commit with a hook, push via Git Credential Manager and via ssh; owner-only sign-in/passphrase steps go to a wizard", "outcome": "pending", "revision": "bd5af597f", "evidence": {"kind": "command", "path": "tests/end_to_end/author_git_live_course.py", "detail": "Partly run, 2026-12-11. Commit with a hook and push over HTTPS pass from the Windows station: the course drove local_changes --live through the installed author-Git runner (Git 2.55.0.windows.3 via cmd/git.exe) on a BPR-Test clone, branch bpr-winauthor-20261211-225630-79e7d1. The pre-commit and pre-push hooks ran under MINGW64 sh, GitHub's tip cfd67ae45257 equalled the head, and the branch was deleted. The credential was the owner's token piped over SSH into a course-only helper, not Git Credential Manager, because the station has no GitHub sign-in. The same course passes on macOS. Still pending, owner only: GCM's own sign-in window during a push, and an ssh push with a passphrase prompt. See docs/verification/RFC-BPR-0114.md, 'Windows live course'."}}]
---

# BPR-2603: The author's own Git runs on Windows

Owner, 2026-12-09: "Yes, file and start", after asking why the author's Git is hidden on Windows.

## Investigation


## 1. Reason
Not a bug or a known Windows defect: **the Windows half was never written.**
- `src/app/src/local_draft_desktop.cpp:41-49` `author_git_qualified = Q_OS_UNIX`. Came in with
  3a44af2ea (BPR-2460, author worktree set-up); BPR-2588 (9558edf8c, 9fe1ef727) reused it to hide
  change runs because they recorded the worktree through this runner and always refused on Windows.
- RFC-BPR-0114 §"The runner is qualified per platform" gives no technical reason, only that
  Commit/Push are absent until qualified. RFC-BPR-0115 Boundaries inherits it.
- `src/adapters/git/src/installed_author_git.cpp` (1046 lines) is `#if Q_OS_UNIX` throughout; the
  `#else` branches are stubs:
  - `launch()` (569-656): QProcess with `setChildProcessModifier(unix_descriptor_sweep::bound)`,
    `setUnixProcessParameters(CloseFileDescriptors|CreateNewSession|...)`; Windows returns `unavailable`.
  - worktree file port `read/write/create/remove` (691-960): no-follow walk via `open(O_DIRECTORY)`,
    `openat`, `fstatat(AT_SYMLINK_NOFOLLOW)`, compare-then-replace via temp + rename; Windows returns `io`.
  So both the process launch and the link-safe file editor (used by restore/apply in change runs) are missing.
- Nothing points to credential helper/askpass, line endings or identity problems as the cause; they are
  simply unqualified (see risks).

## 2. What already exists for Windows
- Review-side isolated Git (`installed_git_process.cpp`, ~11k lines) runs on Windows and is qualified:
  `CreateProcess` launch with `windows_standard_handles::launch_restriction` (handle-list = the
  descriptor sweep's counterpart), Job Object kill-on-close/terminate (~1470-1540), reparse-point and
  hard-link refusal via `CreateFileW(FILE_FLAG_OPEN_REPARSE_POINT)` (361-420), sharing-violation retry
  (`windows_sharing_retry.hpp`), UTF-8 path text (`path_text`), `windows_workspace_guard`.
- `src/platform/`: `windows_standard_handles.hpp`, `windows_private_object.hpp`,
  `windows_sharing_retry.hpp`, `durable_volume_identity.hpp`.
- `src/adapters/workspace/local_workspace_source.cpp` already has a `_WIN32` no-follow read path.
- gh runner and agent adapter launch on Windows. Core rules (`author_git_unqualified`) are platform-free.
So most building blocks are there; the author runner just never adopted them.

## 3. Work to turn it on (rough size)
1. **Windows `launch()` in installed_author_git.cpp** (S–M, ~1-2 days): reuse the review runner's
   handle-list restriction + Job Object (ideally lift that pair into `process_support` or a shared
   helper so both runners use one copy; `architecture_boundaries` restricts who may call the handle-list
   API, so add the author runner as a named owner). `CREATE_NEW_PROCESS_GROUP`/no console window instead
   of `CreateNewSession`; keep `GIT_TERMINAL_PROMPT=0`; leave the author's environment (HOME/USERPROFILE,
   GCM) intact.
2. **Windows worktree file port** (M, ~2-3 days): no-follow walk with `CreateFileW(FILE_FLAG_OPEN_REPARSE_POINT
   | FILE_FLAG_BACKUP_SEMANTICS)` per component, refuse reparse points/hard links, compare-then-replace via
   `SetFileInformationByHandle(FileRenameInfo)` or `ReplaceFileW`, sharing retry for AV/indexers. Reuse the
   workspace adapter's `_WIN32` reader. Handle `\`/`/`, case-insensitive names, reserved names (CON, aux.c),
   and the rejection of absolute/drive/UNC paths (`aPath.front()=='/'` check is POSIX-only).
3. **Flip the switch** (XS): `author_git_qualified` true on Windows; update RFC-0114/0115 text, product
   contract, BPR-2588's note; the `_WIN32` branch of `local_draft_self_review_desktop_public_path` flips back.
4. **Tests** (M):
   - `tests/workspace_contract/author_worktree_tests.cpp`, `local_draft_change_run_tests.cpp`,
     `local_changes_tests.cpp`: run on the Windows station (junction/symlink/hardlink refusals,
     changed-file refusal, create-not-over, remove-only-if-expected, CRLF + `core.autocrlf=true` worktree,
     non-ASCII and long paths).
   - Launch: no inherited handles (mirror the review runner's handle-leak test), cancellation kills the
     tree (Job Object), deadline, output cap, stdin null.
   - End to end: `local_draft_author_desktop_public_path` and `local_draft_self_review_desktop_public_path`
     on Windows; `application_review_round_trip_composition_contract`, `architecture_boundaries`.
   - Live course on BPR-Test from the Windows machine: commit with a pre-commit hook (Git for Windows' sh),
     push through Git Credential Manager (HTTPS) and through ssh/agent, GPG/SSH signing prompt if configured.
   - Attended wizard for owner-only checks: GCM's own sign-in window appears and returns; a passphrase dialog.
   Total: roughly 1–1.5 weeks of agent work plus a Windows-station run and one wizard.

## 4. Risks
- Credential helpers/askpass: GCM and ssh-agent may need a console or a GUI; with no console and
  `GIT_TERMINAL_PROMPT=0` a hook or helper that wants a TTY will hang to the deadline or fail. Needs the live course.
- Job-object kill may kill a GCM/ssh-agent child the author expects to persist (use breakaway or accept).
- Hooks run via Git for Windows' bundled sh; slow first run (AV) vs the deadline.
- Sharing violations from AV/indexers/IDEs on write/rename: retry policy needed (exists).
- Line endings: autocrlf/eol filters mean the bytes the file port compares can differ from what Git
  stores; compare-then-replace must work on worktree bytes only (it does on POSIX), and change-run diffs
  may show whole-file CRLF noise.
- Path rules: case-insensitivity, 8.3 short names, MAX_PATH without `core.longpaths`.
- BPR-2602 (Update from target with agent) inherits all of this; it can ship hidden on Windows meanwhile.

## Delivered (2026-12-10)

Commit 504887685 on the lane. The Windows station ran bd8178732, which has
the same code.

- `src/platform/include/bpr/platform/windows_kill_on_close_job.hpp` holds the
  kill-on-close job, moved out of `installed_git_process.cpp`. Both runners
  use it together with `windows_standard_handles::launch_restriction`.
- `installed_author_git.cpp` has the Windows launch and the Windows worktree
  file port that AC1 and AC2 describe.
- `author_worktree.cpp` (core): a worktree folder may be a drive-absolute
  Windows path. The new folder is joined to its parent with the parent's own
  separator.
- The tests found Windows differences that are not defects. Git for Windows
  lists worktrees with `/`. The set-up dialog quotes a path that contains
  `\`. `*`, `?` and `:` cannot name a Windows file. The rows now compare
  folders as paths and use names Windows allows.

## Live course from Windows (2026-12-11)

`tests/end_to_end/author_git_live_course.py` (commit `bd5af597f`) passed
from the Windows station: commit with a pre-commit hook and push over HTTPS
through the runner's Windows launch, with both hooks run by Git for Windows'
sh. GitHub's branch was the clone's HEAD and the branch was deleted. The
credential was the owner's token piped over SSH into a credential helper set
only in the course's environment. GCM was not involved and nothing was
stored. Evidence: `docs/verification/RFC-BPR-0114.md`, "Windows live
course".

## Left for the owner (AC5)

Two legs remain, and only the owner can do them at the Windows machine:
Git Credential Manager's own sign-in window, and an ssh passphrase. The
station has no GitHub sign-in, and both prompts need the owner's desktop
session. Run the same course without `--token-stdin` and GCM answers. Wizard
outline:

1. A frozen `freeze --live` build on the Windows machine, opened on a scratch
   clone of MikeMarcin/BPR-Test that has a pre-commit hook writing a file.
2. In Author, commit a change. The hook runs, and the agent checks for its
   file.
3. Push over HTTPS. Git Credential Manager's sign-in window appears and the
   owner signs in. The agent checks that the branch is on BPR-Test.
4. Push over ssh with a passphrase-protected key. The passphrase prompt or
   agent appears and the owner types the passphrase. The agent checks the
   branch.
5. The agent removes the branches it made on BPR-Test.


## Windows Author window follow-up (2026-12-11)

The five Windows Debug courses pass with the plain dirty-clone window
regression at `dd8a7412acaa`. The previously reported zero-files state
in frozen build `361826ac657b` still needs a native Windows check. The
wizard guides the owner through opening the frozen candidate on a clone whose single tracked edit
can be checked in Git, then guides the owner's GCM and SSH courses after
that window check. AC5 stays open. See the
[Windows follow-up evidence](../../verification/RFC-BPR-0114.md#windows-author-window-follow-up-2026-12-11).

## Windows status rechecked 2026-12-12

The [integrated regression](../../verification/RFC-BPR-0114.md#main-integration-check-2026-12-12)
preserves the dirty-clone check alongside the newer permission tests.
On JaegAW, the existing review `3d94c7e896baec6cff45f84458655e8a` is
ready at sequence 2 with no returned answer. The active guide
`9a4a69ab-d107-4787-bf2c-d427a275ad4f` has 0 of 8 steps completed.
The two state directories are `attended-state` and `wizard-state` in
`C:\bpr-winev\bpr2603-finish-evidence-20261211`. AC5 remains open.
