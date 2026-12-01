---
schema: "implement-rfc.card.v1"
id: "BPR-2435"
title: "An in-app update relaunches the app as a Dock launch would"
status: "Done"
rfcs: []
depends_on: ["BPR-0947", "BPR-0948", "BPR-0983", "BPR-2043"]
priority: "P1"
platforms: ["mac"]
metadata: {"kind":"defect","defect":true,"mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"628653018","reservation":"docs/issues/_reservations/BPR-2435--BPR-2435--49bbe42e7bc1.json","origin":"owner, 2026-11-30: \"When we do an update from within the app it seems to relaunch the app with a different environment than the macOS dock launch. Specifically it doesn't have my accounts configured or the github cli.\"","related":["BPR-0948","BPR-2366","BPR-2395","BPR-2401"],"acceptance":["AC1","AC2","AC3","AC4"]}
---

# BPR-2435: An in-app update relaunches the app as a Dock launch would

## The owner's words

"When we do an update from within the app it seems to relaunch the app with a
different environment than the macOS dock launch. Specifically it doesn't have
my accounts configured or the github cli."

## Cause

The update helper (`Contents/MacOS/bpr_update_helper`) started the replaced
application by `posix_spawn` of `BetterPullReview.app/Contents/MacOS/BetterPullReview`
with an empty environment (`src/adapters/update/src/macos_update_helper.cpp`,
since BPR-0948). The helper is itself started by the app with an empty
environment, so the relaunched app was a child of the helper with no `HOME`,
`PATH` or `TMPDIR`:

- No `HOME`: Qt's `QDir::homePath()` falls back to `/`, so the GitHub CLI
  configuration the app reads and hands `gh` was `/.config/gh`, not
  `~/.config/gh`: no accounts.
- No `PATH`: `QStandardPaths::findExecutable("gh")` and `("git")` search
  nothing. `gh` is still looked for in `/opt/homebrew/bin`, `/usr/local/bin`
  and `/opt/local/bin`, but a `gh` elsewhere, and Git, were not found.
- No `TMPDIR`: temporary and single-instance paths differ from a Dock launch.

The profile registry root was not affected: the update journal binds the
application-state root and the relaunched process takes it from there
(`release_update_installation::join`, `state_root`).

A Dock launch is started by LaunchServices under launchd with the login
session's environment (`HOME`, `PATH=/usr/bin:/bin:/usr/sbin:/sbin`,
`TMPDIR`, `SHELL`, `SSH_AUTH_SOCK`).

## Change

- `src/adapters/update/src/macos_update_helper.cpp`: the helper now starts the
  replacement through LaunchServices: `/usr/bin/open -n <installed bundle>
  --args --bpr-update-transaction <id>`, run with an empty environment and
  waited for (`open` returns once the app is launched, about 50 ms, not when it
  is ready). `open` merges its own environment into the launched one, so with
  none the app receives exactly the session's, parented by launchd, at the
  installed bundle path. `-n` makes sure a new instance receives the
  transaction argument even if another copy with the bundle identifier runs.
  A non-zero `open` exit is a failed launch, which keeps the journal's
  recovery as before. `detail::relaunch_process_for` names the exact command.
- `install_effects::launch` now receives the installed bundle rather than its
  executable (`macos_update_transaction.cpp`).
- `docs/architecture/release-updater.md` and the docstring of
  `tests/scripts/verify_release_update_install.py` say so. In the signed
  qualification course the relaunched app now runs outside the course's
  `sandbox-exec`, as it does in production; its state stays in the guarded
  root through the journal's state root.

How the app finds `gh` from any launch is unchanged: `PATH`, then
`/opt/homebrew/bin`, `/usr/local/bin`, `/opt/local/bin` (BPR-1791), with the
configuration under `HOME`.

## Acceptance

- AC1. The helper starts the replacement through LaunchServices on the exact
  installed bundle path with only `--bpr-update-transaction <id>` as
  arguments, passing none of its own environment.
- AC2. An application `open` starts that way from an empty environment
  receives the login session's environment (`HOME`, `PATH`, `TMPDIR`) and
  launchd as its parent, as a Dock launch does.
- AC3. The update transaction is unchanged otherwise: the transaction course
  (participants, receipt, interrupted boundaries, failed launch, recovery,
  sealed control) passes, and the replacement is launched from the installed
  path, not its transaction copy.
- AC4. Format and clang-tidy are clean on the changed translation units; the
  architecture boundary checks and the documentation gate pass.

## Verification

macOS arm64, dev preset (Debug). Lane commit 628653018 on main `9ca533ec5`.

| Criterion | Check | Result |
|---|---|---|
| AC1 | `release_update_transaction` (`relaunch_goes_through_launch_services`): program `/usr/bin/open`, arguments `-n <bundle> --args --bpr-update-transaction <id>`, empty environment | pass |
| AC2 | Probe outside the repository: a background-only scratch bundle that records its environment, opened with `env -i FOO_FROM_CALLER=1 /usr/bin/open -n <bundle> --args --bpr-update-transaction abc`. It received the arguments, parent `/sbin/launchd`, `HOME=/Users/<owner>`, `PATH=/usr/bin:/bin:/usr/sbin:/sbin`, `TMPDIR`, `SHELL`, `SSH_AUTH_SOCK`, plus `FOO_FROM_CALLER` (so `open` passes its caller's variables, which is why the helper runs it with none). `open` returned in 0.05 s for an app that never checks in | pass |
| AC3 | `release_update_transaction`, including the new check that the launched bundle is the installed path | pass |
| AC4 | `_coding-standard/scripts/format.py` and `format_check.py` (clang-format 22.1.8); `_coding-standard/scripts/tidy.py --warnings-as-errors` on `macos_update_helper.cpp`, `macos_update_transaction.cpp`, `release_update_transaction_tests.cpp` (one finding, a missing `reserve`, fixed); `architecture_boundaries`, `architecture_boundary_contract`; `scripts/verify_documentation.py` | pass |

## Limits

- The helper that relaunches is the one in the bundle being replaced. An
  update from a release without this change still relaunches the old way; the
  first update that relaunches as a Dock launch is one from a release that
  carries this change. Until then, quitting and reopening from the Dock after
  an update restores the session environment.
- No real signed update was run (no release published, no live release used).
  The signed qualification course (`verify_release_update_install.py`) was
  not run; it is release-time evidence.
- A real update on the owner's Mac, from a build with this change to a later
  one, is the owner-only confirmation: accounts and the GitHub CLI present
  after Install and Restart.
