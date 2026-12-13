---
schema: "implement-rfc.card.v1"
id: "BPR-1742"
title: "Dispose of PCRE2's JIT-stack advisory for the Qt 6.12.0 releases"
status: "Blocked"
rfcs: ["RFC-BPR-0038"]
depends_on: []
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1742--BPR-1743--04a7cd1de032.json","found_by":"RFC-0038 security-audit port, 2026-10-22","found_at":"4e318b625","related_cards":["BPR-0962"],"triage_20261026":{"date":"2026-10-26","disposition":"updated","reason":"AC2 answered 2026-10-23; AC1 retargeted to current artifacts; AC3 was missed by v0.3.3 and v0.3.4 and carries to the next release."},"milestone_plan":{"id":"bpr-1742-qt-advisory","path":"docs/rfcs/plans/bpr-1742-qt-advisory/milestone-plan.json"}}
blocked_by: "release-security-inputs"
---

# BPR-1742: Dispose of PCRE2's JIT-stack advisory for the Qt 6.12.0 releases

## Finding

PCRE2 [GHSA-r9hj-j2rw-4q3m](https://github.com/PCRE2Project/pcre2/security/advisories/GHSA-r9hj-j2rw-4q3m)
(`CVE-2026-103111`) is fixed in PCRE2 10.49. Grype's feed does not report it,
so it never appears as a scanner row.

The pinned Qt 6.12.0 source (`qtbase-everywhere-src-6.12.0.tar.xz`,
`a951bd16…1307`) bundles PCRE2 10.48. Its JIT stack-growth stub in
`pcre2_jit_compile.c` is the one the 2026-10-16 follow-up found unfixed.
Qt's x86_64 and Windows paths assign a growable 32–512 KiB JIT stack and
retry, which is the mechanism the advisory affects.

On Qt 6.11.2, v0.3.0's independent `dd6` adoption disposed of it as
"reviewed product attacker-pattern exclusion, no arbitrary extension
immunity". No v0.3.1 or v0.3.2 record carries that to Qt 6.12.0. The v0.3.1
reviews covered the raw rows, and the PCRE2 rows had dropped out with 10.48.
See the [RFC-BPR-0038 ledger](../../verification/RFC-BPR-0038.md#which-02x-conclusions-still-describe-current-rows).

The owner's 2026-10-16 known-issues deferral named this advisory, but only
for Qt 6.11.2 and the 0.2.x packages. Its recheck trigger fired when Qt
6.12.0 was selected
([release policy](../../security/release-policy.md#owner-decision-on-known-upstream-qt-issues-2026-10-16)).

## Acceptance

- AC1: An independent reviewer records a decision on this advisory for each
  current exact artifact: v0.3.1 Mac, Windows and Ubuntu, the v0.3.2 Mac
  prerelease, and any later Qt 6.12.x candidate. The decision states each
  architecture's JIT status and the pattern-origin bound it relies on, and
  carries a recheck trigger. Insufficient evidence stays pending.
- AC2: The owner answers one Accept/Reject question in a short attended
  session: whether the 2026-10-16 known-issue deferral extends to this
  advisory and to Windows bundled zlib `CVE-2026-85091` on Qt 6.12.0.
- AC3: The next release's security record names this advisory explicitly,
  rather than relying on the raw scanner rows.

## Boundary

No Qt fork or private patch. A fix arrives through an official Qt release.
This card grants no release, trust or security-owner approval.

## Owner decision, 2026-10-23

AC2 is answered in chat: "Yes that decision carries over to 6.12.0 and
continues to carry over until Qt releases the fix." The 2026-10-16 known-issue
deferral covers this advisory and Windows bundled zlib `CVE-2026-85091` on Qt
6.12.0 and on every later Qt release that still carries them, until an
official Qt release ships the fix. The [release policy](../../security/release-policy.md#owner-decision-on-known-upstream-qt-issues-2026-10-16)
records it. AC1 (an independent reviewer's per-artifact decision) and AC3 (the
next release's security record naming the advisory) remain open; this grants
no release or security-owner approval.

## Triage, 2026-10-26

The artifact list in AC1 is out of date. The v0.3.1
and v0.3.2 artifacts it names have been superseded by v0.3.3 and v0.3.4.
Both are still built on the pinned Qt 6.12.0 (`cmake/BprQtProvider.cmake`)
and its bundled PCRE2 10.48. Read AC1 as covering the current published
artifacts, v0.3.4 on macOS, Windows and Ubuntu, plus any later Qt 6.12.x
candidate. The older artifacts are history and need no decision of their
own. AC3 is still unmet: neither the v0.3.3 nor the v0.3.4 security record
names `GHSA-r9hj-j2rw-4q3m` explicitly, and the
[v0.3.4 results](../../verification/release-v034-results.md) cite only the
Qt known-issue decision. It carries to the next release. AC2 stays
answered, as recorded above. The card has been triaged, so it moves from
Inbox to Ready.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Qt is still pinned at 6.12.0 (cmake/BprQtProvider.cmake:16). AC2 is answered (release-policy.md:182-187). AC1 and AC3 are open: no release record from v0.4.0 or later names GHSA-r9hj. Needs refreshing: the artifact list should name the current 0.4.x artifacts.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Package review refresh 2026-12-12

The [qualification ledger](../../verification/RFC-BPR-0038.md#pcre2-package-inventory-2026-12-12)
now links the exact package queue through v0.6.0-build.156. It includes
the earlier packages named above, stable 0.5.5 on all three platforms and
the newer Mac preview. Qt 6.12.1 inventories identify BundledPcre2 10.49.
An independent reviewer still needs to record AC1 against the actual
slices and pattern sources. A version string cannot decide that question.
AC2 remains answered. The release scan now emits the named review for AC3
on both empty and nonempty reports. The next release must retain it in
its security record. No new release was made for this check.

`verify_release_vulnerability_scan_tests.py` passed 10 tests, including
a universal Mac inventory, conflicting module versions, missing evidence
and an advisory also reported by the scanner. The 22 tests in
`verify_release_security_tests.py` passed.
