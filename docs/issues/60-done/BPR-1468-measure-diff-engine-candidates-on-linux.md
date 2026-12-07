---
schema: "implement-rfc.card.v1"
id: "BPR-1468"
title: "Qualify the adopted diff stack on Linux"
status: "Done"
rfcs: ["RFC-BPR-0082"]
depends_on: ["BPR-1467", "BPR-1485", "BPR-1481", "BPR-1480"]
priority: "P2"
platforms: ["linux"]
metadata: {"mandate_revision":"diff-engine-evaluation-r4","rescoped":"2026-10-13: owner delegated the decision (\"decide\"); the coordinating session rescoped candidate measurement to qualification of the adopted stack","original_title":"Measure the diff-engine candidates on Linux","triage_20261026":{"date":"2026-10-26","disposition":"updated","reason":"All dependencies are Done."}}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"0ab3df682","evidence":{"kind":"command","detail":"Ubuntu 26.04 WSL2 x86_64, i9-10900KF, GCC 15.2.0, CMake 4.4.2, Ninja 1.13.2, qualification-release (Release). The tree holds libbpr_xdiff.so (55,048 bytes) and no xdiff archive; readelf shows diff_xdiff_equivalence and better_pull_review_large_review NEEDED libbpr_xdiff.so, ldd resolves it, neither defines an xdl_ symbol, the library exports 30. dtl 1.21 and rapidfuzz-cpp 3.3.4 are header-only pins under _bpr with no library built from them."}},{"criterion":"AC2","outcome":"pass","revision":"0ab3df682","evidence":{"kind":"command","detail":"ctest -R '^(core_diff_.*|core_review_comment_range|core_review_round_trip|core_review_cycle_.*|application_diff_host|architecture_boundar.*|...audits)$' -j4 in qualification-release: 30 of 30 pass, including core_diff_model/compute/intraline/compute_components/compute_benchmark/semantics/transition, core_review_round_trip, eleven core_review_cycle_*, core_review_comment_range, application_diff_host, architecture_boundaries, architecture_boundary_contract and architecture_boundary_entry_contract."}},{"criterion":"AC3","outcome":"pass","revision":"0ab3df682","evidence":{"kind":"command","detail":"compare_with_l_myers_indent.py over the regenerated corpus (86 pairs, 78 oracles, 0 oracle mismatches): 86 of 86 compared, segments and pairs digests and publication equal to macOS-L-raw.json for all 86, GitHub hunk agreement 78 of 78. Intraline digests differ from that October recording for 57 pairs (and approximate for bench-100000-30), and differ identically on macOS: the tool's raw output at 0ab3df682 is byte-identical on Linux x64 Release and macOS arm64 Debug (SHA-256 9e524b8e...e94, committed as docs/verification/RFC-BPR-0082/xdiff-equivalence-0ab3df682.tsv). The recording predates BPR-1537's word-token intraline.","path":"docs/verification/RFC-BPR-0082/xdiff-equivalence-0ab3df682.tsv"}},{"criterion":"AC4","outcome":"pass","revision":"0ab3df682","evidence":{"kind":"command","detail":"package_runtime_contract, dependency_modernization_contract, release_package_audit_contract, release_security_audit_contract, runtime_audit_contract and binary_dependency_audit_contract pass on Linux at 0ab3df682. The released 0.5.5 build 151 Ubuntu DEB (19acbfd0c, SHA-256 889082dc...04a0) carries /usr/lib/betterpullreview/libbpr_xdiff.so, NEEDED with RUNPATH $ORIGIN by better_pull_review, the MCP and avatar helpers, none defining xdl_; ThirdParty/THIRD-PARTY-NOTICES.txt and SOURCE-OFFERS.txt carry the LGPL-2.1-or-later xdiff notice and offer; the corresponding-source ZIP holds git-xdiff-2.56.0.tar.xz and the git-xdiff-2.56.0-build rebuild project. No xdiff provider, notice or packaging change since 19acbfd0c."}}]
---

# BPR-1468: Qualify the adopted diff stack on Linux

Part of [RFC-BPR-0082](../../rfcs/RFC-BPR-0082-diff-engine-evaluation.md).

## Rescope, 2026-10-13

This card first ran the harness of
[BPR-1466](../60-done/BPR-1466-opt-in-diff-engine-evaluation-harness.md) on the
Linux station, measuring every candidate against the first-party baseline.
That comparison is moot: the macOS decisions adopted linked xdiff
([BPR-1485](../60-done/BPR-1485-adopt-linked-xdiff-as-the-primary-line-matcher.md)),
dtl intraline ([BPR-1481](../60-done/BPR-1481-compute-intraline-ranges-with-dtl.md))
and rapidfuzz-cpp pairing
([BPR-1480](../60-done/BPR-1480-compute-line-pair-similarity-with-rapidfuzz.md)),
the first-party primary matcher is deleted, and the opt-in evaluation build is
retired. Asked whether to keep or rescope this card, the owner answered
"decide" on 2026-10-13; the coordinating session decided to rescope it to
qualifying the adopted stack on Linux. The
[owner delegation](../../rfcs/RFC-BPR-0082-diff-engine-evaluation.md#owner-delegation-on-linux-and-windows-qualification--2026-10-13)
is recorded in the RFC. The original acceptance is kept below, superseded.

## Acceptance

- **AC1:** On Linux, xdiff builds only as its own shared library
  (`libbpr_xdiff.so`) and the application links it dynamically; dtl and
  rapidfuzz-cpp build as pinned header-only libraries linked only by the core.
  The platform's toolchain and hardware are recorded.
- **AC2:** The diff suites (`core_diff_*`, `core_review_comment_range`,
  `core_review_round_trip`, `core_review_cycle_*`, `application_diff_host`) and
  both architecture-boundary checks pass on Linux.
- **AC3:** The BPR-1485 equivalence tool
  (`tests/evaluation/xdiff_equivalence`, `compare_with_l_myers_indent.py`)
  run over the evaluation corpus reproduces the macOS digests in
  `docs/verification/RFC-BPR-0082/macOS-L-raw.json` for every pair (segments,
  pairs and intraline), showing cross-platform determinism, and reports GitHub
  hunk agreement 78 of 78.
- **AC4:** The package and release audits pass on Linux:
  `package_runtime_contract`, `dependency_modernization_contract`,
  `release_package_audit_contract`, `release_security_audit_contract`,
  `runtime_audit_contract` and `binary_dependency_audit_contract`, and the
  platform's package carries the xdiff shared library with its LGPL notice,
  offer and corresponding source.

## Superseded acceptance (before the 2026-10-13 rescope)

- **AC1:** Linux results for every size class and every measurement item,
  including P against Git 2.39 and the current release and stop-to-return with
  process kill and reap, are committed beside the macOS results, with the
  baseline in the same runs and the hardware recorded.
- **AC2:** Cross-platform determinism is checked against the macOS outputs, and
  the report's gate table and decisions are updated with the Linux results.

## Triage, 2026-10-26

Every dependency is Done ([[BPR-1467]],
[[BPR-1480]], [[BPR-1481]], [[BPR-1485]]), and the 2026-10-18 placement
amendment keeps this qualification owed. The card moves to Ready for the
Linux station. Pure xdiff matching now lives in core ([[BPR-1619]]), so
qualify the adopted stack at its current location.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Linux qualification of the adopted diff stack owed.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Linux qualification (2026-12-07, at `0ab3df682`)

Station: the Windows 11 PC's Ubuntu 26.04 LTS WSL2 guest (owner, 2026-12-07:
"Windows, WSL Ubuntu, Intel Mac should all be reachable from ssh"), Intel
i9-10900KF, 20 logical CPUs, kernel 6.18.33.2-microsoft-standard-WSL2,
GCC 15.2.0, CMake 4.4.2, Ninja 1.13.2. Tree: `cmake --preset
qualification-release` (Release, tests on), the selected rows' `test_prep/`
targets and `tool_diff_xdiff_equivalence`, `-j 8`.

- **AC1.** `libbpr_xdiff.so` is the only xdiff build output; no xdiff
  archive exists. `readelf -d` on `diff_xdiff_equivalence` and
  `better_pull_review_large_review` shows `NEEDED libbpr_xdiff.so`, `ldd`
  resolves it to the tree's copy, and neither executable defines an `xdl_`
  symbol (the library exports 30). dtl 1.21 and rapidfuzz-cpp 3.3.4 are
  extracted header-only under `_bpr/`; nothing is built from them.
- **AC2.** 30 of 30 pass in one `ctest -j4` run: every `core_diff_*` row,
  `core_review_comment_range`, `core_review_round_trip`, the eleven
  `core_review_cycle_*` rows, `application_diff_host`, `architecture_boundaries`,
  `architecture_boundary_contract` and `architecture_boundary_entry_contract`,
  with the AC4 audits.
- **AC3.** The corpus was regenerated on the station with
  `prepare_corpus.py --stage … --git /usr/bin/git` from the two pinned Git
  archives (SHA-256 and size checked): 86 pairs, 78 with a GitHub oracle,
  0 oracle mismatches.
  `compare_with_l_myers_indent.py build/qualification-release/tests/evaluation/xdiff_equivalence/diff_xdiff_equivalence <corpus> docs/verification/RFC-BPR-0082/macOS-L-raw.json`:
  pairs compared 86 of 86; GitHub hunk agreement **78 of 78**; segments and
  pairs digests, publication and reason equal for all 86. The intraline
  digests of 57 pairs, and the approximate flag of `bench-100000-30`, differ
  from the October recording, and they differ **identically on macOS**: the
  same tool built on the Mac (`core-only`, arm64, Debug) over the same corpus
  bytes at `0ab3df682` printed byte-identical output to the Linux Release
  build (SHA-256 `9e524b8e35ac317f0b012182546104400f947b878efda16fb41044af46048e94`,
  [committed](../../verification/RFC-BPR-0082/xdiff-equivalence-0ab3df682.tsv)).
  The recording predates [[BPR-1537]]'s word-token intraline, so the literal
  "reproduces `macOS-L-raw.json`" cannot hold on any platform today; what AC3
  shows, cross-platform determinism, does: every digest matches the Mac's at
  the same revision.
- **AC4.** `package_runtime_contract`, `dependency_modernization_contract`,
  `release_package_audit_contract`, `release_security_audit_contract`,
  `runtime_audit_contract` and `binary_dependency_audit_contract` pass. The
  platform package is the released 0.5.5 build 151 Ubuntu DEB (`19acbfd0c`,
  SHA-256 `889082dc783a4dbde0a3acad36686a08f3c4fd608d504d87710559fc7bd804a0`,
  matching its `.sha256`): it carries `/usr/lib/betterpullreview/libbpr_xdiff.so`,
  which `better_pull_review` and both helpers need through `RUNPATH $ORIGIN`
  and none defines; `ThirdParty/THIRD-PARTY-NOTICES.txt` and `SOURCE-OFFERS.txt`
  name Git's xdiff under LGPL-2.1-or-later (xhistogram.c BSD-3-Clause, EDL
  1.0) as a separately replaceable shared library with its written offer; the
  corresponding-source ZIP holds `git-xdiff-2.56.0.tar.xz` and the
  `git-xdiff-2.56.0-build/` rebuild project. Nothing in the xdiff provider,
  notices or packaging changed between `19acbfd0c` and `0ab3df682`.

Logs on the station: `~/bpr-lq-a9e6/runs/bpr1468/` (`facts.txt`,
`linkage.txt`, `ctest.log`, `junit.xml`, `equivalence.txt`, `linux-raw.tsv`,
`package.txt`). [[BPR-1470]] still waits for [[BPR-1469]] (Windows).
