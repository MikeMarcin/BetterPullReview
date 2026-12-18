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
acceptance: []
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

Paused: the shared disk fell below 5 GiB (4.7 GiB free) while the first
targeted build waited for a jobserver token, so building stopped as
instructed. Nothing has been compiled yet. Passing so far without a build:
`architecture_boundaries` and `core_dependency_boundary` (0 violations),
`architecture_boundary_contract` (190 tests OK, every rule covered, with a
new case for `arch.file-manager-launcher`), clang-format 22 on every changed
C++ file, and the documentation gate (`DOCUMENTATION_OK`).

Next: with disk restored, `cmake --build --preset dev --target
test_better_pull_review_file_manager_reveal_core_tests test_file_reveal_host
test_file_reveal_menu`, run the three ctest rows, build the composition,
reseal `application_review_round_trip_composition_contract`'s app digest,
run tidy on the changed sources and the documentation gate, then record
evidence and move this card to 60-done.
