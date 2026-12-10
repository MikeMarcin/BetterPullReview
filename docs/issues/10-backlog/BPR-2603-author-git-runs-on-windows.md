---
schema: "implement-rfc.card.v1"
id: "BPR-2603"
title: "The author's own Git runs on Windows"
status: "Backlog"
rfcs: ["RFC-BPR-0114", "RFC-BPR-0115"]
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2603--BPR-2603--800fe43a34ca.json", "kind": "feature", "found_by": "owner asked why author Git is hidden on Windows, 2026-12-09", "related_cards": ["BPR-2588", "BPR-2602", "BPR-2460"]}
acceptance: [{"criterion": "AC1. installed_author_git launches Git on Windows with the review runner's handle restriction and job object, shared rather than copied, no console window, author's environment intact", "outcome": "pending", "revision": "db2ab613a", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC2. The author worktree file port works on Windows: no-follow walk refusing reparse points and hard links, compare-then-replace, sharing retry, Windows path rules", "outcome": "pending", "revision": "db2ab613a", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC3. author_git_qualified is true on Windows; Commit, Push, change runs and Update from target appear there; RFC-BPR-0114/0115 and the product contract updated", "outcome": "pending", "revision": "db2ab613a", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC4. Author worktree, change-run and local-changes contract tests and both local-draft desktop public paths pass on the Windows station", "outcome": "pending", "revision": "db2ab613a", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC5. Live course from Windows on BPR-Test: commit with a hook, push via Git Credential Manager and via ssh; owner-only sign-in/passphrase steps go to a wizard", "outcome": "pending", "revision": "db2ab613a", "evidence": {"kind": "observation", "detail": "Not started."}}]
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
