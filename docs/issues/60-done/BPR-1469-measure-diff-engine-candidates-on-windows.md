---
schema: "implement-rfc.card.v1"
id: "BPR-1469"
title: "Qualify the adopted diff stack on Windows"
status: "Done"
rfcs: ["RFC-BPR-0082"]
depends_on: ["BPR-1467", "BPR-1485", "BPR-1481", "BPR-1480"]
priority: "P2"
platforms: ["win"]
metadata: {"mandate_revision":"diff-engine-evaluation-r4","rescoped":"2026-10-13: owner delegated the decision (\"decide\"); the coordinating session rescoped candidate measurement to qualification of the adopted stack","original_title":"Measure the diff-engine candidates on Windows","triage_20261026":{"date":"2026-10-26","disposition":"updated","reason":"All dependencies are Done."}}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "41a34fe0b", "evidence": {"kind": "command", "detail": "Windows 11 Home 10.0.26300 x64, i9-10900KF, MSVC 19.51.36260, SDK 10.0.26100.0, CMake 4.4.2, Visual Studio 18 generator, windows-qualification-release (Release). The tree builds bpr_xdiff.dll (44,032 bytes) with its import library bpr_xdiff.lib (69 public symbols, DLL name bpr_xdiff.dll) and no static xdiff archive; dumpbin /dependents lists bpr_xdiff.dll for better_pull_review.exe and diff_xdiff_equivalence.exe, each importing only xdl_diff from it; the DLL exports 33 names, 30 of them xdl_. dtl and rapidfuzz are header-only extractions under _bpr/dtl and _bpr/rapidfuzz with no library built from them."}}, {"criterion": "AC2", "outcome": "pass", "revision": "41a34fe0b", "evidence": {"kind": "command", "detail": "ctest --preset windows-qualification-release -R '^(core_diff_.*|core_review_comment_range|core_review_round_trip|core_review_cycle_.*|application_diff_host|architecture_boundar.*|<the six AC4 audits>)$' -j 4: 30 of 30 pass, including core_diff_model/compute/intraline/compute_components/compute_benchmark/semantics/transition, core_review_round_trip, eleven core_review_cycle_*, core_review_comment_range, application_diff_host, architecture_boundaries, architecture_boundary_contract and architecture_boundary_entry_contract."}}, {"criterion": "AC3", "outcome": "pass", "revision": "41a34fe0b", "evidence": {"kind": "command", "detail": "Corpus regenerated with prepare_corpus.py from the Windows checkout (86 pairs, 78 oracles, 0 oracle mismatches; both Git archives SHA-256 and size checked). The Release diff_xdiff_equivalence.exe fed as compare_with_l_myers_indent.py feeds it printed 86 rows byte-identical to docs/verification/RFC-BPR-0082/xdiff-equivalence-0ab3df682.tsv (SHA-256 9e524b8e...e94), the Linux x64 and macOS arm64 output; GitHub hunk agreement 78 of 78. The literal macOS-L-raw.json intraline digests predate BPR-1537 on every platform, as BPR-1468 recorded.", "path": "docs/verification/RFC-BPR-0082/xdiff-equivalence-0ab3df682.tsv"}}, {"criterion": "AC4", "outcome": "pass", "revision": "41a34fe0b", "evidence": {"kind": "command", "detail": "package_runtime_contract, dependency_modernization_contract, release_package_audit_contract, release_security_audit_contract, runtime_audit_contract and binary_dependency_audit_contract pass on Windows in the AC2 run. The released 0.5.5 build 151 MSI (19acbfd0c, SHA-256 e9930511...b1d7, matching its .sha256) holds bpr_xdiff.dll (59,656 bytes), better_pull_review.exe, both helpers, THIRD-PARTY-NOTICES.txt and SOURCE-OFFERS.txt in its File table; the notices name xdiff from Git 2.56.0 as the bpr_xdiff shared library beside better_pull_review.exe under LGPL-2.1-or-later (xhistogram.c BSD-3-Clause, EDL 1.0), the offer describes it as separately replaceable, and the Windows corresponding-source ZIP (SHA-256 cfca3408...30f3) holds git-xdiff-2.56.0.tar.xz and the git-xdiff-2.56.0-build rebuild project. Nothing in the xdiff provider, notices or packaging that touches xdiff changed between 19acbfd0c and 41a34fe0b."}}]
---

# BPR-1469: Qualify the adopted diff stack on Windows

Part of [RFC-BPR-0082](../../rfcs/RFC-BPR-0082-diff-engine-evaluation.md).

## Rescope, 2026-10-13

This card first ran the harness of
[BPR-1466](../60-done/BPR-1466-opt-in-diff-engine-evaluation-harness.md) on the
Windows station, measuring every candidate against the first-party baseline.
That comparison is moot: the macOS decisions adopted linked xdiff
([BPR-1485](../60-done/BPR-1485-adopt-linked-xdiff-as-the-primary-line-matcher.md)),
dtl intraline ([BPR-1481](../60-done/BPR-1481-compute-intraline-ranges-with-dtl.md))
and rapidfuzz-cpp pairing
([BPR-1480](../60-done/BPR-1480-compute-line-pair-similarity-with-rapidfuzz.md)),
the first-party primary matcher is deleted, and the opt-in evaluation build is
retired. Asked whether to keep or rescope this card, the owner answered
"decide" on 2026-10-13; the coordinating session decided to rescope it to
qualifying the adopted stack on Windows. The
[owner delegation](../../rfcs/RFC-BPR-0082-diff-engine-evaluation.md#owner-delegation-on-linux-and-windows-qualification--2026-10-13)
is recorded in the RFC. The original acceptance is kept below, superseded.

## Acceptance

- **AC1:** On Windows, xdiff builds only as its own shared library
  (`bpr_xdiff.dll`) and the application links it dynamically; dtl and
  rapidfuzz-cpp build as pinned header-only libraries linked only by the core.
  The platform's toolchain and hardware are recorded.
- **AC2:** The diff suites (`core_diff_*`, `core_review_comment_range`,
  `core_review_round_trip`, `core_review_cycle_*`, `application_diff_host`) and
  both architecture-boundary checks pass on Windows.
- **AC3:** The BPR-1485 equivalence tool
  (`tests/evaluation/xdiff_equivalence`, `compare_with_l_myers_indent.py`)
  run over the evaluation corpus reproduces the macOS digests in
  `docs/verification/RFC-BPR-0082/macOS-L-raw.json` for every pair (segments,
  pairs and intraline), showing cross-platform determinism, and reports GitHub
  hunk agreement 78 of 78.
- **AC4:** The package and release audits pass on Windows:
  `package_runtime_contract`, `dependency_modernization_contract`,
  `release_package_audit_contract`, `release_security_audit_contract`,
  `runtime_audit_contract` and `binary_dependency_audit_contract`, and the
  platform's package carries the xdiff shared library with its LGPL notice,
  offer and corresponding source.

## Superseded acceptance (before the 2026-10-13 rescope)

- **AC1:** Windows results for every size class and every measurement item,
  including P against Git 2.39 and the current release and stop-to-return with
  process kill and reap, are committed beside the macOS results, with the
  baseline in the same runs and the hardware recorded.
- **AC2:** Cross-platform determinism is checked against the macOS outputs, and
  the report's gate table and decisions are updated with the Windows results.

## Triage, 2026-10-26

Every dependency is Done ([[BPR-1467]],
[[BPR-1480]], [[BPR-1481]], [[BPR-1485]]), and the 2026-10-18 placement
amendment keeps this qualification owed. The card moves to Ready for the
Windows station. Pure xdiff matching now lives in core ([[BPR-1619]]), so
qualify the adopted stack at its current location.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Windows qualification of the adopted diff stack owed.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Windows qualification (2026-12-08, main `41a34fe0b`)

Station: the native Windows 11 PC (JaegAW, `ssh aito-main-win`), Windows 11
Home 10.0.26300 x64, Intel i9-10900KF (20 logical CPUs), MSVC 19.51.36260,
Windows SDK 10.0.26100.0, CMake 4.4.2 with the Visual Studio 18 generator, Git
for Windows 2.55.0. Tree: `cmake --preset windows-dev` built as
`windows-qualification-release` (Release, tests on) in `C:\bpr-winev\source`,
a fresh tree, run from Interactive Limited scheduled tasks. The checkout was
main `41a34fe0b` plus this lane's test-only commits (the hash-evaluation CNG
arm and the Git metadata canary course of [[BPR-1448]] and [[BPR-1462]]); no
product source differed from main.

- **AC1.** `bpr_xdiff.dll` (44,032 bytes) is the only xdiff build output
  besides its import library `bpr_xdiff.lib` (69 public symbols, DLL name
  `bpr_xdiff.dll`); there is no static xdiff archive. `dumpbin /dependents`
  lists `bpr_xdiff.dll` for `better_pull_review.exe` and
  `diff_xdiff_equivalence.exe`, and each imports only `xdl_diff` from it; the
  DLL exports 33 names, 30 of them `xdl_`. dtl and rapidfuzz are extracted
  header-only under `_bpr/dtl` and `_bpr/rapidfuzz`; nothing is built from
  them.
- **AC2.** 30 of 30 pass in one `ctest --preset
  windows-qualification-release -j 4` run: every `core_diff_*` row,
  `core_review_round_trip`, the eleven `core_review_cycle_*` rows,
  `core_review_comment_range`, `application_diff_host`,
  `architecture_boundaries`, `architecture_boundary_contract` and
  `architecture_boundary_entry_contract`, with the AC4 audits.
- **AC3.** The corpus was regenerated from the Windows checkout with
  `prepare_corpus.py` (run in the PC's Ubuntu guest over `/mnt/c`, both Git
  archives SHA-256 and size checked): 86 pairs, 78 with a GitHub oracle,
  0 oracle mismatches. The Release `diff_xdiff_equivalence.exe`, fed exactly as
  `compare_with_l_myers_indent.py` feeds it, printed 86 rows **byte-identical**
  to the [committed Linux and macOS output](../../verification/RFC-BPR-0082/xdiff-equivalence-0ab3df682.tsv)
  (SHA-256 `9e524b8e35ac317f0b012182546104400f947b878efda16fb41044af46048e94`):
  segments, pairs and intraline digests, publication, reason and the
  approximate flag agree for every pair across the three platforms, and GitHub
  hunk agreement is **78 of 78**. As [[BPR-1468]] recorded, the October
  `macOS-L-raw.json` intraline digests predate [[BPR-1537]] on every platform;
  cross-platform determinism, which AC3 exists to show, holds.
- **AC4.** `package_runtime_contract`, `dependency_modernization_contract`,
  `release_package_audit_contract`, `release_security_audit_contract`,
  `runtime_audit_contract` and `binary_dependency_audit_contract` pass. The
  platform package is the released 0.5.5 build 151 MSI (`19acbfd0c`, SHA-256
  `e993051125aa1b9ecc21607e1313e21f00de8ccf4b9b656a3ae08c17f531b1d7`,
  matching its `.sha256`). Its File table, read on the station through the
  Windows Installer API without installing, holds `bpr_xdiff.dll`
  (59,656 bytes) beside `better_pull_review.exe` and both helpers, with
  `THIRD-PARTY-NOTICES.txt` and `SOURCE-OFFERS.txt`. The notices name xdiff
  from Git 2.56.0 as the `bpr_xdiff` shared library beside
  `better_pull_review.exe` under LGPL-2.1-or-later (xhistogram.c
  BSD-3-Clause, EDL 1.0); the offer describes it as a separately replaceable
  shared library; and the Windows corresponding-source ZIP (SHA-256
  `cfca3408af954fca209e8d1be1b42ab4b9d70ac461c47061adf7740536fe30f3`) holds
  `git-xdiff-2.56.0.tar.xz` and the `git-xdiff-2.56.0-build/` rebuild project.
  Between `19acbfd0c` and `41a34fe0b` nothing in the xdiff provider, its
  sources or its notices changed; `packaging/` changed only the Python floor
  and the Windows upgrade floor.

Logs on the station: `C:\bpr-winev\a49\evidence\` (`diffrows\`,
`windows-raw.tsv`, `xdiff2\`), the corpus log `C:\bpr-winev\a49\corpus.log`.
[[BPR-1470]] can now close RFC-BPR-0082.
