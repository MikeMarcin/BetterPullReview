---
schema: "implement-rfc.card.v1"
id: "BPR-1789"
title: "The Windows desktop app opens no console window"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1789--BPR-1790--55a3d3d1a1c6.json","kind":"defect","found_by":"owner chat, 2026-10-27","related_rfcs":["RFC-BPR-0014"],"milestone_plan":{"id":"bpr-1789-windows-desktop-launch","path":"docs/rfcs/plans/bpr-1789-windows-desktop-launch/milestone-plan.json"}}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"d1390d85d1f863a9a878bd58dba5d2dcde4d3a05","evidence":{"kind":"command","detail":"Matched the native preview hash and checked both Windows PE headers, desktop subsystem 2 and bpr subsystem 3. Current package_runtime_tests.py desktop contract passes with the same subsystem and entry point."}},{"criterion":"AC2","outcome":"pass","revision":"a0479832cb1cfa19e5e9b73b22f142bc2063bff7","evidence":{"kind":"observation","detail":"Explorer accepted on the exact d1390d85d Windows preview in decision c8fe5311-448f-433b-9968-ec061fc4e454. Verified its SHA-256 and ran bpr --help on that preview with exit 0. The Release application at a0479832c passed the startup failure contract with both redirected stderr markers. Full hashes and setup on the card."}}]
---

# BPR-1789: The Windows desktop app opens no console window

## Request

The owner, 2026-10-27, with a photograph of a console window titled with the
install path and showing `AGENT_WORKSPACE_RECOVERY_REFUSED:path=omitted:repair-required`:

> When I launch the app on Windows I also get this console window I don't
> think that should happen

## Cause

No target set `WIN32_EXECUTABLE`, so `app_better_pull_review` linked with the
console subsystem and Windows opened a console for it.

## Built

- `src/app/CMakeLists.txt`: the desktop app is `WIN32_EXECUTABLE`; under MSVC
  it links `/ENTRY:mainCRTStartup`, so the CRT still calls `main()` and
  startup is unchanged. `bpr` (`app_bpr`), the command-line tool, stays a
  console program.
- The app's terminal diagnostics already write through
  `GetStdHandle(STD_ERROR_HANDLE)` and drop a record they cannot deliver, so
  with no console they are dropped quietly, and a parent that redirects
  stderr still receives them.

## Acceptance

- AC1. The desktop uses the Windows GUI subsystem. The `bpr` command stays
  a console application.
- AC2. A native Windows launch from Explorer or the Start menu opens the
  application without a console. A parent redirecting stderr receives the
  diagnostic markers and `bpr --help` prints its help.

## Direct verification on 2026-12-13

The Explorer acceptance in the Windows handoff at `67a0ae687` belongs to
the native preview at `d1390d85d`. The owner accepted the application
opening without a console in session `4f7a49c1b1e03a8e4f0c7adb46a3ceee`,
decision `c8fe5311-448f-433b-9968-ec061fc4e454`, fingerprint `426cab8d`.
I checked that preview again on JaegAW. Its desktop SHA-256 matches the
recorded `4b771a73502be21771491968b9b461b91c3545ece84426a02954b57923cf9059`.
The desktop PE subsystem is 2, and the command-line program’s is 3.
Running that `bpr.exe --help` returned zero and three lines of help.
`PackageRuntimeTests.test_windows_desktop_app_opens_no_console` passed on
main. The GUI subsystem setting and MSVC entry point agree with the preview.

I reran `tests/end_to_end/startup_failure_source_contract.cmake` against
the native Windows Release application at `a0479832c`, SHA-256
`7c580165a0e64267bedac25bea68ebfbeed026d07d3652c7a4d28aed9380b2bc`.
The contract empties PATH. The build tree alone and a copy with only Qt
and mimalloc stopped in the loader with `0xc0000135`. With the matching
`bpr_xdiff.dll` alongside them in a private staging directory, the application
returned 1 as expected. The parent received `STARTUP_FAILED` on stdout
and both `STARTUP_FAILED_CAUSE` and `STARTUP_FAILURE_SOURCE` on stderr.

The Explorer launch satisfies AC2. Installed shortcuts, per-user and
per-machine installation remain separate work on [[BPR-1788]]. The original
recovery refusal belongs to [[BPR-1790]].
