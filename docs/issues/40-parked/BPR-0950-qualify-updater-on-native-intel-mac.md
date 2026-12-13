---
schema: "implement-rfc.card.v1"
id: "BPR-0950"
title: "Qualify the release updater on native Intel Mac hardware"
status: "Parked"
rfcs: ["RFC-BPR-0035"]
depends_on: ["BPR-0948"]
platforms: ["mac"]
metadata: {"native_architecture":"x86_64","owner_deferral":{"date":"2026-09-20","mandate_revision":"r3","source":"Explicit owner amendment after the M4 blocker","nonblocking_for":["RFC-BPR-0035","BPR-0949","BPR-0911","BPR-0912"]}}
parked_on: "human-review"
---

# Qualify the release updater on native Intel Mac hardware

## Scope and owner amendment

On 2026-09-20 the owner explicitly deferred Intel Mac updater validation from
RFC-BPR-0035 milestone 4 and closeout to this separate follow-up. This is an
acceptance amendment, not an observation that Intel execution passed. This card
is outside the adopted `rfc0035-auto-updater` plan and must not gate BPR-0949,
BPR-0911, BPR-0912, M4 or RFC-BPR-0035 closeout. It creates no reverse dependency
from those cards. Live private-release/vault evidence and canonical RFC dependency
rules were not waived.

The current evidence is native Apple Silicon execution of production-signed,
notarized universal packages. Their x86_64 slices and any Rosetta execution do
not establish native Intel behavior. The release operator must supply an Intel
Mac and explicitly scoped disposable installation roots for this later course.

## Acceptance

- AC-01: Bind the actual Intel Mac/OS, committed source, signed/notarized baseline
  and strictly newer universal candidate, archive/executable digests and helper
  identity. Include the current native menu correction, or explicitly account for
  every source difference from the qualified candidate.
- AC-02: Exercise the actual menu/Settings, explicit Download and Install gestures,
  cooperative multi-window/process shutdown, exact healthy-start receipt and
  truthful progress/result. Verify retained window identities, synthetic drafts
  and indeterminate publication records without retrying a remote publication.
- AC-03: Exercise helper timeout without forced termination, missing-receipt
  rollback, interrupted-rename recovery and transaction-owned cleanup on native
  Intel hardware. Record exact commands, outcomes and retained recoverable state.
- AC-04: Update the updater ledger and operator/platform claims with the observed
  Intel evidence and its limits; leave commands quiescent and clean only owned
  disposable resources. Do not infer live private-service/vault coverage from
  fixture authority or hardware coverage from universal headers/Rosetta.

## Verification and execution record

Not run. Allocation and owner deferral occur in run `rfc0035-20260920`, segment
`m4-post-block-intel-deferral`, mandate `r3`. Existing Apple Silicon evidence is
on [[BPR-0948]] and in the [ledger](../../verification/RFC-BPR-0035.md). This card
authorizes no publication, tag, push, live credential/service access or replacement
of the developer's installed application. Later execution needs its own bounded
assignment; no new unattended hardware work or attended session starts here.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Needs a native Intel Mac; the owner deferred it and it blocks nothing.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Current candidate (2026-12-07)

The criteria above already bind to the actual baseline and the strictly newer candidate, not a version: the next run binds to the current release candidate and a strictly newer one, and records their identities. The Apple Silicon evidence on [[BPR-0948]] stays evidence for its exact packages only. The owner, 2026-12-07: "Windows, WSL Ubuntu, Intel Mac should all be reachable from ssh". The native Intel Mac is the SSH host `intel-mbp` (MacBookPro15,1, x86_64, macOS 15.8.1; see `docs/development/intel-ubuntu-qualification-host.md`), so the hardware is no longer missing; an ordinary-user disposable account on it is still needed.

## Native Intel Mac pass, 2026-12-07

The owner made a native Intel Mac reachable on 2026-12-07 ("Windows, WSL
Ubuntu, Intel Mac should all be reachable from ssh"): `ssh intel-mbp`, Intel
Core i9-8950HK (x86_64; no Rosetta translation, `sysctl.proc_translated` is an
unknown OID), macOS 15.8.1 (24H32). The agent steps ran there over ssh under
`~/bpr-agent-20261207`. The owner's installed
`/Applications/BetterPullReview.app` (0.2.1) and their profile were not touched:
the guard below hashed its `Info.plist` and executable before and after.
The card moves to Parked on human review for the desktop steps listed at the
end.

**Packages (AC-01).** Baseline 0.5.4 build 111,
`BetterPullReview-0.5.4-macos-universal.zip` `8574c44a…ec10`, executable
`7f5f87a4…75fd`, helper `e2d57b33…9686`. Candidate 0.5.5 build 151,
`BetterPullReview-0.5.5-macos-universal.zip` `c67747db…25ae`, executable
`8e4a4b8e…f832`, helper `a0e161d3…223b`. Both zips equal their published
`.sha256` and GitHub asset digests. Both verify with
`codesign --verify --deep --strict`. `spctl` reports `accepted`,
`source=Notarized Developer ID` (YTQKP2V2A8) for both. Every executable is
`x86_64 arm64`. The driver source is `0604cdd84` (main, after 0.5.5).

**Courses (AC-03, fixture and signed).** A `qualification-release` tree of
`0604cdd84` was built natively on the Intel Mac. That needed two local
deviations, because the Mac's Xcode 16.2 / Apple clang 17 is older than the
release toolchain (SDK 26.5). First, `-fexperimental-library`: that libc++
hides `std::stop_token` without it. Second, a `-Wno-error` compiler launcher:
Apple clang 17 reports enumerator `feedback_label_role` in
`github_conversation_model.hpp` as shadowing the function of that name in
`feedback_label_marks.hpp`. Neither deviation changes a source file.
`ctest --preset qualification-release -R
'^(release_update_transaction|release_update_native_staging|release_update_recovery|application_release_update_public_path|application_release_update_look|application_update_lifetime_refusal_public_path)$'`
passed 6 of 6, 24.8 s. `file` reports the test drivers as Mach-O x86_64.

The signed rollback ran under the guard:
`qualification_guard.py --allowed-root ~/bpr-agent-20261207/qual
--target-root …/qual/rollback --live-root /Applications/BetterPullReview.app
--live-file …/Contents/Info.plist --live-file …/Contents/MacOS/BetterPullReview --
python3.13 tests/scripts/verify_release_update_install.py --scenario rollback`,
with the 0.5.4 zip as baseline, the 0.5.5 zip as target and the native
`release_update_public_path` and `release_update_transaction` drivers. It passed.
The prepare stopped at `after-old-rename`. The signed 0.5.4 helper inside the
transaction's `backup.app` ran `--recover` natively on x86_64. The result is
transaction `ccb49a54-6d3f-4418-b320-c039b6e2f349`, phase 11. The installed
executable is again exactly `7f5f87a4…75fd` and its signature verifies. The
course reports `native-retained-state:pass`, `applications_quiescent: true`,
and both live files unchanged.

**Still open.**

- AC-02, the whole criterion: the menu and Settings, Download and Install
  gestures, cooperative multi-window shutdown, the healthy-start receipt,
  retained windows, drafts and indeterminate records.
- AC-03, signed scenarios: `success`, `timeout` and `missing-receipt` start
  the signed app natively under Cocoa and quit it through its own UI, so they
  need the console session.
- AC-04: the ledger update, once those pass.

The owner's wizard on intel-mbp shares a disposable standard account with
[[BPR-0959]].

## Signed candidate identities on 2026-12-13

I verified the [three Mac packages](../../verification/RFC-BPR-0035.md#native-intel-packages-on-2026-12-13)
on native Intel hardware. The universal executables and signed helpers
are bound to builds 111, 151 and 156 and their exact source commits.
Each contains the native menu correction. For the next updater checks
the baseline is 0.5.5 build 151 and the target is 0.6.0 build 156.
The earlier rollback remains evidence for 111 to 151 only.

## Intel recovery on 2026-12-13

The [Intel record](../../verification/RFC-BPR-0035.md#intel-interrupted-rename-on-2026-12-13)
binds the current native drivers, the six passing fixture tests, signed
staging of 156 and recovery of 151 after the old application moved.
The restored executable and helper matched exactly. Both synthetic
drafts and the unresolved write survived. AC-03 still needs the signed
timeout and missing receipt cases. The interactive AC-02 checks, signed
success and final AC-04 qualification remain open.

The disposable login and private root guide is active in session
`76ff3731-84bf-4033-8651-62592bf739f4`, with state at
`/Users/jaeger/.attended-review-state/bpr-native-accounts-20261213.ysy05o8c/intel-update/state`. It
establishes the console prerequisites only. The owner’s installed app
must remain untouched.
