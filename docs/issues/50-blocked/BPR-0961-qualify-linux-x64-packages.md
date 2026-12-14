---
schema: "implement-rfc.card.v1"
id: "BPR-0961"
title: "Qualify the Linux x64 packages"
status: "Blocked"
rfcs: ["RFC-BPR-0038"]
depends_on: ["BPR-0957"]
milestone: "M8 UX/UI and clean-target verification"
platforms: ["linux"]
metadata: {"milestone_plan":{"id":"rfc-bpr-0014-release-readiness","path":"docs/rfcs/plans/rfc-bpr-0014-release-readiness/milestone-plan.json"}}
blocked_by: "wsl2-wslg-desktop-vault"
---

# Qualify the Linux x64 packages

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

## Owner amendment 2026-10-11 — selected Ubuntu 26.04 route

The owner selected Ubuntu 26.04 x86_64 for the next release, replacing Ubuntu
24.04 and removing RHEL/RPM from the selected release set. Linux is an optional
convenience distribution. [BPR-1386](../60-done/BPR-1400-prepare-ubuntu-2604-release-route.md)
prepares DEB/per-user mechanics with a glibc 2.43 ceiling under
`release-next-20261011-ubuntu2604-r2`. WSL2 is a valid ordinary binary producer;
WSL/WSLg observations remain narrower than clean Ubuntu desktop/install/vault
qualification. The original acceptance below is retained as authored history.
For current AC1, test the Ubuntu 26.04 DEB and default per-user archive; RPM and
the two obsolete selected baselines are no longer required. AC2/AC3's complete
rendered, authenticated, Secret Service, purge/residual and removal obligations
remain pending, along with independent trust/security acceptance. No package is
built or qualified by the owner's amendment, and this card stays Blocked.

## Owner amendment 2026-10-16 — Ubuntu 26.04 under WSL2/WSLg

The owner selected Ubuntu 26.04 x86_64 under WSL2/WSLg on JaegAW as the tested
Linux environment, replacing the clean native Ubuntu desktop. The owner
confirmed it under
[BPR-1743](../60-done/BPR-1743-confirm-or-withdraw-the-october-16-qualification-matrix-amendment.md)
on 2026-10-23 UTC: "Windows 11 and ubuntu wsl2 are tested. If it works on other
things is unproven, but not disallowed." Other distributions and native Linux
desktops are untested, not refused: the amendment adds no install check and
changes no package floor.

The current AC1, set by the 2026-10-11 section above, now runs under
WSL2/WSLg on JaegAW. AC2/AC3 are
unchanged in substance, with Secret Service, rendering, purge, residual and
removal observed in that environment. The original acceptance below stays as
authored history; its "clean Ubuntu desktop" and "native" wording is superseded
for the environment only. A WSL shell build or producer run still does not
satisfy any criterion. The ordinary-user WSLg install, launch, authentication,
rendered course, Secret Service vault behavior, purge and removal must be
observed on the exact DEB and per-user archive. No package is qualified by this
amendment, and this card stays Blocked. See the
[RFC amendment](../../rfcs/RFC-BPR-0038-native-package-release-security-qualification.md#owner-amendment-2026-10-16--tested-windows-and-linux-environments).

## Original acceptance (before the 2026-10-11 Linux scope amendment)

- AC1: Declare and test the oldest supported native Linux x64 baseline; install exact DEB and RPM candidates, document package-manager privileges and provide the RFC's default per-user path, then launch, authenticate through an authorized safe route and open a fixture PR to the exact selected-file comparison.
- AC2: Exercise real high-DPI source/navigation, one shared alignment controller and DiffLinkMap, keyboard/focus/accessibility, diagnostic preview and maintenance interactions; inspect desktop/hicolor/plugin integration on the delivered package.
- AC3: Uninstall and explicitly purge disposable owned roots and inspect documented Secret Service/file/cache residuals; bind evidence to package/source/distribution/runtime identities.

## Verification and execution record

Imported under mandate r1 at RFC base
`d0a8a6dda005af12b3818234f4878a9f48a44146`; all criteria remain pending.
M8 r3 reconciled the available bpr-linux station: Ubuntu 26.04 LTS x86_64 under
WSL, which the later amendments made the target. Existing unrelated Docker images/containers were not changed.
No DEB/RPM qualification or desktop/vault claim was inferred from WSL or a
container. The station's existing dirty MASK lock remains protected and its
writer lease is free. Native acceptance needs the ordinary-user WSLg desktop
with Secret Service on that distribution.
See the [M8 ledger](../../verification/RFC-BPR-0014.md#milestone-8-native-candidates-and-pending-acceptance).

## Target environment (current)

Ubuntu 26.04 x86_64 under WSL2/WSLg on JaegAW (SSH host `aito-main-win`, WSL
distribution `Ubuntu`), per the owner's 2026-10-11 and 2026-10-16 amendments
above, confirmed by [[BPR-1743]]. The packages are the Ubuntu 26.04 DEB and
the default per-user archive, with the glibc 2.43 ceiling the 2026-10-11 route set.
Ubuntu 24.04 and RHEL 10/RPM are outside the selected set; the M2 baseline
declaration that named them (glibc 2.39, the
[M2 rationale](../../architecture/release-readiness.md#package-and-security-work-allocation))
is superseded and kept only in this card's history. The next run binds to the
current release candidate and records its identities; no earlier package is
qualified. Owner, 2026-12-07: "Windows, WSL Ubuntu, Intel Mac should all be
reachable from ssh"; SSH reaches the distribution, but the ordinary-user WSLg
desktop, Secret Service and rendered course still have to be observed there.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Needs refreshing: its 'M2 baseline declaration' names Ubuntu 24.04 and RHEL 10, which the board README and the 2026-10-11/10-16 amendments replaced with Ubuntu 26.04 WSL2 on JaegAW.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Refreshed (2026-12-07)

The Ubuntu 24.04 and RHEL 10 baseline text is replaced by the current target
above, as the 2026-11-15 audit asked. No criterion changes and nothing is
newly qualified.

## Direct check on 2026-12-13

The [Ubuntu package checks](../../verification/RFC-BPR-0038.md#ubuntu-package-checks-on-2026-12-13)
bind both 0.5.5 build 151 artifacts to their signed inventory. Both
extracted runtimes passed their self-test under Xvfb on the specified
distribution. Installation, the WSLg desktop and account, Secret
Service, purge and removal remain open. AC1 to AC3 still require the
selected candidate on the installed system.
