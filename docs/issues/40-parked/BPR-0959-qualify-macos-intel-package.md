---
schema: "implement-rfc.card.v1"
id: "BPR-0959"
title: "Qualify the macOS Intel package"
status: "Parked"
rfcs: ["RFC-BPR-0038"]
depends_on: ["BPR-0957"]
milestone: "M8 UX/UI and clean-target verification"
platforms: ["mac"]
metadata: {"milestone_plan":{"id":"rfc-bpr-0014-release-readiness","path":"docs/rfcs/plans/rfc-bpr-0014-release-readiness/milestone-plan.json"}}
parked_on: "human-review"
---

# Qualify the macOS Intel package

Bounded work from the immutable RFC-BPR-0014 authored issue plan. The live
RFC and its owner amendments remain authoritative. Reuse inherited evidence
only for unchanged inputs; this card is unaccepted until its direct criteria pass.

## Owner amendment r4 — successor qualification

This unchanged-criteria standalone follow-up now belongs to
[RFC-BPR-0038](../../rfcs/RFC-BPR-0038-native-package-release-security-qualification.md).
RFC-0014 closes only its implemented foundation. No pending criterion, native
observation, trust/security gate or human decision is accepted by this transfer.
Paths, blocked state and exact historical evidence remain intact. The
[successor ledger](../../verification/RFC-BPR-0038.md) records the latest Qt 6.11.2
candidates, completed PE mechanics, raw 32/30 Grype failures and unanswered
Windows licensing-v002 decision; earlier records below remain historical.

## Acceptance

- AC1: On a clean native macOS 13+ Intel environment install the exact universal candidate per user, launch, authenticate using an authorized safe route and open a fixture PR to the exact selected-file comparison; two Mach-O slices do not prove native execution.
- AC2: Exercise real rendered high-DPI source/navigation, the shared alignment controller and DiffLinkMap, keyboard/focus/accessibility, diagnostic preview and maintenance interactions with objective native evidence.
- AC3: Uninstall and explicitly purge disposable owned roots and inspect documented credential/file/cache residuals. RFC-0035's Intel updater deferral does not waive this separate RFC-0014 package requirement.

## Verification and execution record

Imported under mandate r1 at RFC base
`d0a8a6dda005af12b3818234f4878a9f48a44146`; all criteria remain untested.
M8 r3 found an arm64 Mac and the JaegAW Windows/WSL stations, but no native
Intel Mac. The exact universal 0.1.3 candidate at
`6ad716350c7f2e02a1b00370ea49cd5b77ce4c15` has both slices; neither those slices
nor Rosetta is native Intel evidence. A clean macOS 13+ Intel account/operator
is the concrete prerequisite. No baseline or updater-deferral substitution
was made. See the [M8 ledger](../../verification/RFC-BPR-0014.md#milestone-8-native-candidates-and-pending-acceptance).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Needs a native Intel Mac. Candidate 0.1.3 is stale.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Current candidate (2026-12-07)

The universal 0.1.3 candidate `6ad71635` is stale. The next run binds to the current release candidate, built from the release then in progress, and records its own source, package and executable identities. The records above stay evidence for their exact 0.1.3 candidate only; none of them transfers to a later build. The owner, 2026-12-07: "Windows, WSL Ubuntu, Intel Mac should all be reachable from ssh". The native Intel Mac is the SSH host `intel-mbp` (MacBookPro15,1, x86_64, macOS 15.8.1; see `docs/development/intel-ubuntu-qualification-host.md`), so the hardware is no longer missing; an ordinary-user disposable account on it is still needed.

## Native Intel Mac pass, 2026-12-07

The owner made a native Intel Mac reachable on 2026-12-07 ("Windows, WSL
Ubuntu, Intel Mac should all be reachable from ssh"): `ssh intel-mbp`, a
MacBook Pro with an Intel Core i9-8950HK (x86_64, `arch` = `i386`, no Rosetta
translation: `sysctl.proc_translated` is an unknown OID there), macOS 15.8.1
(24H32), Xcode 16.2 and Command Line Tools with Apple clang 17. The
blocker `native-intel-environment` no longer holds. The card moves to Parked on
human review: what an agent can do over ssh is done below, and what is left
needs an ordinary-user desktop session, Gatekeeper's first-open dialog and the
owner's eyes.

Agent work ran under `~/bpr-agent-20261207` on that Mac only. The owner's
installed `/Applications/BetterPullReview.app` (0.2.1), their profile and their
login keychain were not opened or changed.

| Step | Command | Result |
|---|---|---|
| Candidate | `curl` of `BetterPullReview-0.5.5-macos-universal.zip` and `.dmg` from release `0.5.5` | zip `c67747db…ae`, dmg `7b42a1ec…a6`, both equal to the published `.sha256` and GitHub asset digests |
| Bundle | `ditto -x -k`; `Info.plist` | `com.gamecoretech.betterpullreview` 0.5.5 build 151 |
| Slices | `lipo -archs`, `vtool -show-build -arch x86_64` on all six `Contents/MacOS` executables | `x86_64 arm64` each; minos 14.4, SDK 26.5. Executable `BetterPullReview` `8e4a4b8e…832`, `bpr_update_helper` `a0e161d3…23b` |
| Signature | `codesign --verify --deep --strict` | valid, satisfies its designated requirement; Developer ID Application: Michael Marcin (YTQKP2V2A8), hardened runtime, timestamp 2026-12-06 22:01 |
| Gatekeeper | `spctl --assess --type execute -vv` | `accepted`, `source=Notarized Developer ID` |
| Ticket | `xcrun stapler validate` | `The validate action worked!` |
| Native CLI | `Contents/MacOS/bpr --help` (signed bundle, unmodified) | prints the `bpr tour` / `bpr draft` usage natively on x86_64 |
| Native self-test | ad-hoc clone of the bundle plus the Qt 6.12.1 `libqoffscreen.dylib` (the release smoke's own method, `docs/development/release-packaging-maintainers.md`), scratch `HOME` holding a disposable `scratch.keychain-db`, `QT_QPA_PLATFORM=offscreen … --self-test` | exit 0, `PUBLIC_PATH_OK`, `NATIVE_PLATFORM_VAULT_SELECTED:true`, `CLI_ENTRY_OFFERED_OK`, `CLI_ENTRY_CARDS:1`, budget 81 of 8,000 ms |

The clone's executables were resealed ad hoc, so the self-test row proves
native x86_64 execution of the 0.5.5 code and Qt frameworks, not the
Developer ID seal. A first self-test with a scratch `HOME` and no keychain
failed only on `NATIVE_PLATFORM_VAULT_SELECTED:false`
(`SecKeychainCopyDefault` finds no default keychain there); the disposable
keychain lives in the scratch `HOME`'s own preferences, and the owner's
`security default-keychain` still names their login keychain afterwards.

Still open, all three criteria:

- AC1: install per user from the download in an ordinary account, Gatekeeper's
  first open, sign-in by an authorized route and a pull request to the selected
  file comparison on the native Cocoa desktop.
- AC2: high-DPI source and navigation, the alignment controller and DiffLinkMap,
  keyboard, focus and VoiceOver, diagnostic preview and maintenance, looked at
  on the Intel Mac's own display.
- AC3: uninstall, purge and the residual inspection in that account.

These are the owner's wizard on intel-mbp (prepared by the coordinator; see the
2026-12-07 hand-back). It shares the disposable standard account with
[[BPR-0950]]'s signed-upgrade steps.

## Mac prerelease on 2026-12-13

The [build 156 record](../../verification/RFC-BPR-0038.md#mac-package-checks-on-2026-12-13)
binds the Intel checks to `0c428cc4b`. The matched archives, signed
executables, tickets and native CLI passed the listed checks. All three
criteria still require a clean standard account. The device guide
`9a147bef-4cd8-4fbf-a6f4-acb541a0c4d7` has eleven steps for this Mac,
including a specific comparison, first open and retained-data inspection.
No earlier visual verdict or credential result transfers to build 156.
