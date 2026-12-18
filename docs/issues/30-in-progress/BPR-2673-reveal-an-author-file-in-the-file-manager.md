---
schema: "implement-rfc.card.v1"
id: "BPR-2673"
title: "Reveal Author's local file or worktree in Finder, Explorer or the file manager"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"feature","reservation":"docs/issues/_reservations/BPR-2673--BPR-2673--f7f64b600e98.json","found_by":"owner, 2026-12-18: \"In Author mode, I expect to be able to reveal in Finder to browse to the file when working with a local workspace. Or the equivalent on Windows like Show in Explorer, and whatever they call it on Ubuntu.\"","related_cards":["BPR-2287","BPR-2642","BPR-2062"],"related_rfcs":["RFC-BPR-0113","RFC-BPR-0054"]}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "fdcfdb7d6", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^core_file_manager_reveal$'", "detail": "Passes: the three platform words; offer refused for no worktree, a deleted file and every unsafe path; root plus path in each platform's separators (drive, UNC, / roots); and each launch's exact arguments: open -R, <Windows>\\\\explorer.exe /select,\"item\", dbus-send ShowItems with a percent-encoded address and the containing-folder fallback. Windows and Linux are verified by these arguments only."}}, {"criterion": "AC2", "outcome": "pass", "revision": "fdcfdb7d6", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^application_file_reveal_host$'", "detail": "Passes on a real folder through the shipped workspace source with a recording stub file manager (nothing launched): file, folder and worktree root revealed with the core's plan; missing, out-of-root, relative root, no worktree, a folder link out, the link itself and a file link inside each refused with their reason and no launch (links were made, not skipped); a failed launch reports its words; nothing published after shutdown."}}, {"criterion": "AC3", "outcome": "pass", "revision": "fdcfdb7d6", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_file_reveal_menu$'", "detail": "Passes in the real window for finder, explorer and freedesktop: branch menu (worktree folder, empty path), Files tree beside Copy Relative Path, This update file and folder rows, and the draft file's tab each show Reveal in Finder / Show in Explorer / Show in File Manager and send the worktree path; a deleted file has no menu; no host or no worktree offers none."}}]
---

# BPR-2673: Reveal Author's local file or worktree in the file manager

## What the owner asked

2026-12-18:

> In Author mode, I expect to be able to reveal in Finder to browse to the
> file when working with a local workspace. Or the equivalent on Windows like
> Show in Explorer, and whatever they call it on Ubuntu.

## Change (written, not yet compiled)

- **Core** (`bpr/core/file_manager_reveal.hpp`): `reveal_action_text`
  ("Reveal in Finder", "Show in Explorer", "Show in File Manager"),
  `reveal_offered` (author's worktree bound, admitted relative path, not
  deleted), `decide_reveal_target` (absolute root plus admitted path; Windows
  refuses a colon), `plan_reveal` (`/usr/bin/open -R item`;
  `<Windows>\explorer.exe /select,"item"`; `/usr/bin/dbus-send --session
  --print-reply ... org.freedesktop.FileManager1.ShowItems
  array:string:<file address> string:` with the containing folder as
  fallback), and `reveal_refusal_text`.
- **Host** (`bpr/application/file_reveal.hpp`): `file_reveal_host` opens the
  root through the read-only workspace source on the effect lane, `stat`s the
  item without following links (a link is refused), then hands the core's
  plan to `file_manager_port`; the outcome is published on the decision lane.
  `native_file_manager()` picks the platform.
- **Composition** (`src/app/src/file_manager_launcher.cpp`):
  `system_file_manager` runs the plan with QProcess, no shell, standard
  input null, the Windows launch restriction or the Unix descriptor sweep
  with a new session, a 10 s bound and `kill_process_group_and_reap`;
  Explorer's exit code is ignored; the Linux fallback opens the folder with
  `QDesktopServices`. `local_draft_desktop` composes the host, takes the root
  from the Changes host's subject (never from the window) and shows a failure
  in the status bar. `architecture_boundaries` adds the launcher as a
  QProcess owner with its own boundary rule.
- **Qt**: `local_draft_parts::add_reveal_action` (offered through the core);
  the branch menu reveals the worktree folder (`localDraftRevealWorktree`),
  the Files tree (`filesTreeReveal`), This update's file and folder rows
  (`localChangesReveal`, new row menu) and a draft file's document tab
  (`documentTabReveal`). The Edit view's editor widget is not touched.
- **RFC-BPR-0113** records the owner amendment.

## Acceptance

- AC1 Core: words per platform, offer, path decision and each platform's
  launch arguments (`core_file_manager_reveal`).
- AC2 Host: on a real folder through the shipped workspace source with a
  stub file manager, a file and folder are revealed with the core's plan; a
  missing file, a path out of the root, a relative root, no worktree, and
  links (in and out) are refused with their reason and launch nothing; a
  failed launch reports its words (`application_file_reveal_host`).
- AC3 Qt: each place offers the action under each platform's name and sends
  the worktree path; a deleted file, no worktree and no host offer none
  (`qt_file_reveal_menu`).
- AC4 Gates: clang-format 22, clang-tidy on the changed sources, both
  architecture gates, the composition contract (resealed for the `src/app`
  change) and the documentation gate.

Windows and Linux cannot run here: they are verified by the core's launch
arguments only.

## Status

AC1 to AC3 pass at the merge `fdcfdb7d6` (main `7e47284ec` merged in; the
RFC-BPR-0113 conflict kept both 2026-12-18 amendments). Also passing there:
clang-tidy 22 with warnings as errors on the nine changed production
sources, clang-format 22, both architecture gates, the architecture
contract (190 cases), and the documentation gate.

AC4 is partly open. The composition contract's source checks pass when run
directly (`cmake -P` with no application): the full application, production
manifest and mutation digests are unchanged, because the new launcher and
`local_draft_desktop` sit outside the pinned production manifest. The
contract's source inventory now lists `src/file_manager_launcher.{cpp,hpp}`
with a note. The application run itself is pending. The build compiled
441 of 453 steps, including `local_draft_desktop.cpp` and the launcher, and
was stopped by PID when free disk fell to 4.3 GiB (2.6 GiB at its lowest)
while the composition was being built.

Next: with at least about 4 GiB of headroom above the floor, run
`cmake --build --preset dev --target app_better_pull_review`, then
`ctest --preset dev -R '^application_review_round_trip_composition_contract$'`,
record AC4 and move this card to 60-done.
