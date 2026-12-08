---
schema: "implement-rfc.card.v1"
id: "BPR-1464"
title: "Verify and close RFC-BPR-0083"
status: "Done"
rfcs: ["RFC-BPR-0083"]
depends_on: ["BPR-1454", "BPR-1455", "BPR-1456", "BPR-1457", "BPR-1458", "BPR-1459", "BPR-1460", "BPR-1461", "BPR-1462"]
closeout_for: ["RFC-BPR-0083"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"milestone_plan": {"id": "git-metadata-readers-v1", "path": "docs/rfcs/plans/git-metadata-readers-v1/milestone-plan.json"}, "mandate_revision": "git-metadata-readers-r1", "rfc_base_sha": "9a4f61976bba23727acd77d10c23c041f87208f0", "reservation": "docs/issues/_reservations/BPR-1454--BPR-1464--0c7219d3be8c.json"}
acceptance: [{"criterion": "AC01-AC07", "outcome": "pass", "revision": "41a34fe0b", "evidence": {"kind": "observation", "detail": "Every RFC-BPR-0083 criterion reconciled against RFC_BASE_SHA 9a4f61976 in the closeout checklist; K's Windows canary course (BPR-1462) filled the last pending cell. macOS (Apple clang, Git 2.50.1) 3 of 3 at `a6e8b5234`: `git_metadata_harness` (unclassified=0, unchanged-checkouts=46, writes=0, canary pass with the FIFO and fsmonitor controls firing), `review_cycle_git_reader_scale` and `core_review_cycle_manifest`.", "path": "docs/verification/RFC-BPR-0083-decision.md"}}]
---

# BPR-1464: Verify and close RFC-BPR-0083

RFC base: `9a4f61976bba23727acd77d10c23c041f87208f0`.

Own all seven criteria of [RFC-BPR-0083](../../rfcs/RFC-BPR-0083-git-metadata-readers.md) against the original
baseline. Preserve RFC-BPR-0054's acceptance and every recorded owner answer.

## Acceptance criteria

- **AC01:** The differential harness runs in the workspace contract suite over the corpus with an isolated oracle. It reports agreement for each component and case, reports a missing Git feature as skipped with the version found, and turns red under the negative control.
- **AC02:** Every divergence of each evaluated implementation is classified under H1, and no component's product implementation keeps a silent divergence.
- **AC03:** The extended canary course records containment, no-execution and no-write results for K and for every L component evaluated, on macOS, Linux and Windows.
- **AC04:** Every parser that stays or is adopted has a fuzz target in the existing harness with the oracle defined for it. The BPR-0970 input and the adversarial corpus meet H6, and performance is reported against rule 3.
- **AC05:** Each evaluated candidate has a cost record that lists its license and SPDX expression, the trial packaging result, the binary-size and build-time deltas for each platform, its SHA-256 and reftable status, and the integration size. G's desk check records the reasons it was rejected.
- **AC06:** The committed decision record gives each component's verdict, the gate or rule applied, links to the evidence, and every question answer it relies on. An adopted library sits behind the workspace-adapter port with no type crossing inward. The `core-only` build, the architecture-boundary checks and the documentation gate pass.
- **AC07:** After the decision, a reftable checkout produces Git's HEAD commit, or the refusal or marker chosen under Q2. It never produces an empty `HeadCommit` that looks like an unborn branch.

## Closeout checklist

| Criterion | Check | Result | Revision |
|---|---|---|---|
| **AC01:** The differential harness runs in the workspace contract suite over the corpus with an isolated oracle. It reports agreement for each component and case, reports a missing Git feature as skipped with the version found, and turns red under the negative control. | `git_metadata_harness` (workspace contract suite) over the corpus against an isolated Git oracle | **Pass.** It reports agree, diverge, refused and skipped per component and case for K, skips `case-distinct-files` with the Git version found, and with fix 4 reverted exits 1 with 17 unclassified divergences ([ledger](../../verification/RFC-BPR-0083.md#bpr-1455-and-bpr-1456-the-differential-harness-and-canary-course)). Re-run on this lane: macOS (Apple clang, Git 2.50.1) 3 of 3 at `a6e8b5234`: `git_metadata_harness` (unclassified=0, unchanged-checkouts=46, writes=0, canary pass with the FIFO and fsmonitor controls firing), `review_cycle_git_reader_scale` and `core_review_cycle_manifest`; Windows 3 of 3 at `0d6938d27` ([[BPR-1462]]). | `9a4f61976` baseline; lane on main `41a34fe0b` |
| **AC02:** Every divergence of each evaluated implementation is classified under H1, and no component's product implementation keeps a silent divergence. | H1 registry for K and L | **Pass.** Every K divergence is in the H1 registry ([ledger](../../verification/RFC-BPR-0083.md#bpr-1455-and-bpr-1456-the-differential-harness-and-canary-course)), and the runs on this lane report `unclassified=0`; L's divergences are recorded with its verdict ([L](../../verification/RFC-BPR-0083.md#bpr-1458-candidate-l-libgit2)). K, the only product implementation, keeps no silent divergence; the two the harness found (rule-file bounds, symbolic depth) were fixed in the readers. | `9a4f61976` baseline; lane on main `41a34fe0b` |
| **AC03:** *Amended 2026-10-26.* The extended canary course records containment, no-execution and no-write results for K on macOS, Linux and Windows, and for every L component evaluated on macOS. | Canary course, as amended 2026-10-26 | **Pass.** K: macOS ([[BPR-1456]]; re-run on this lane), Linux (v0.3.4 Ubuntu suites, [[BPR-1463]]) and Windows (named-pipe include, symbolically linked rule files, a junction, hooks/fsmonitor/filter/textconv/pager logger; containment, no execution and no write pass for C1–C6, controls fire; [[BPR-1462]], [ledger](../../verification/RFC-BPR-0083.md#bpr-1462-ks-windows-canary-course-2026-12-08)). L on macOS for every component ([[BPR-1458]]). | `9a4f61976` baseline; lane on main `41a34fe0b` |
| **AC04:** Every parser that stays or is adopted has a fuzz target in the existing harness with the oracle defined for it. The BPR-0970 input and the adversarial corpus meet H6, and performance is reported against rule 3. | `fuzz_git_output` oracles, H6 table, scale bench | **Pass.** K's parsers keep `fuzz_git_output` with round-trip and matcher oracles; the BPR-0970 shape and the adversarial corpus run under 1 s each, and K's scale figures are the rule 3 baseline ([ledger](../../verification/RFC-BPR-0083.md#bpr-1457-fuzz-oracles-adversarial-timing-and-scale)). `review_cycle_git_reader_scale` passes on this lane on macOS and Windows. | `9a4f61976` baseline; lane on main `41a34fe0b` |
| **AC05:** *Amended 2026-10-26.* Each evaluated candidate has a cost record that lists its license and SPDX expression, the trial packaging result, the binary-size and build-time deltas for each platform, its SHA-256 and reftable status, and the integration size. L's binary-size and build-time deltas are the macOS ones. G's desk check records the reasons it was rejected. | Cost records, as amended 2026-10-26 | **Pass.** L's record (licence and SPDX, trial packaging, macOS size and build-time deltas, SHA-256 and reftable status, integration size) is in [BPR-1458](../../verification/RFC-BPR-0083.md#bpr-1458-candidate-l-libgit2); V's and G's, with G's rejection reasons, in [BPR-1459](../../verification/RFC-BPR-0083.md#bpr-1459-candidates-v-and-g). | `9a4f61976` baseline; lane on main `41a34fe0b` |
| **AC06:** The committed decision record gives each component's verdict, the gate or rule applied, links to the evidence, and every question answer it relies on. An adopted library sits behind the workspace-adapter port with no type crossing inward. The `core-only` build, the architecture-boundary checks and the documentation gate pass. | Decision record; boundary and documentation checks | **Pass.** The [decision record](../../verification/RFC-BPR-0083-decision.md) gives each component's verdict (keep K for C1–C6), the rule applied, the evidence and the answers relied on (Q1, Q2 (a); Q3 not asked). Nothing is adopted, so no library crosses the port. On this lane `core-only` builds and `core_dependency_boundary`, `core_boundary_contract`, `architecture_boundaries`, `architecture_boundary_contract` and `architecture_boundary_entry_contract` pass (macOS), the last three also on Windows, and the documentation gate passes. | `9a4f61976` baseline; lane on main `41a34fe0b` |
| **AC07:** After the decision, a reftable checkout produces Git's HEAD commit, or the refusal or marker chosen under Q2. It never produces an empty `HeadCommit` that looks like an unborn branch. | Reftable under Q2 (a) | **Pass.** A checkout with `extensions.refStorage = reftable` is refused by name (`git_repository_refusal::reftable`, `core_review_cycle_manifest`), and the harness `reftable` case is a classified refusal for C1–C3, C5 and C6 (C4, discovery, agrees with Git) on macOS and Windows; no empty `HeadCommit` is produced ([[BPR-1454]], [[BPR-1461]], [ledger](../../verification/RFC-BPR-0083.md#bpr-1454-and-bpr-1461-reader-fixes-and-the-reftable-refusal)). | `9a4f61976` baseline; lane on main `41a34fe0b` |

## Continuation

Frontier on 2026-10-13 (main `03cc7bea4`). Done on macOS: [[BPR-1454]],
[[BPR-1461]], [[BPR-1455]], [[BPR-1456]], [[BPR-1457]], [[BPR-1458]],
[[BPR-1459]] and [[BPR-1460]]. Evidence: [verification ledger](../../verification/RFC-BPR-0083.md)
and [decision record](../../verification/RFC-BPR-0083-decision.md) (K kept for
C1–C6; Q3 not asked; reftable refused under Q2 (a) with no candidate that reads
it).

Remaining before closeout: [[BPR-1462]] (Windows: extend the POSIX-only
canaries, then run the readers, harness, canary course and libgit2 cost
measurements) and [[BPR-1463]] (Linux: the same runs), each with the station
procedure on its card. Then AC03 and AC05 gain their Windows and Linux halves,
the decision record's pending H2 and H5 cells are filled, and this card checks
AC01–AC07 against `9a4f61976`.

Known unrelated failures on main at this frontier: `test_network_isolation_manifest`
(seven `application_source_pr_*` rows without entries), `contained_temporary_usage_contract`
(`tests/hash_evaluation/run_hash_evaluation.py`) and `msvc_secure_crt_contract`
(`tests/adapters_qt/conversation_cards_view_tests.cpp`).

## Owner amendment, 2026-10-26

The owner accepted RFC-BPR-0083's [2026-10-26 amendment](../../rfcs/assets/git-metadata-readers-v1/proposed-owner-amendment-2026-10-26.md). AC03 now
reads: K on macOS, Linux and Windows, and every L component evaluated on
macOS. AC05's deltas for L are the macOS ones. [[BPR-1463]] is Done for K on
v0.3.4's Linux evidence and is no longer a dependency. The only thing left
before closeout is [[BPR-1462]], K's Windows canary course, which fills the
decision record's last pending cell, K's Windows H2.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Waits only on BPR-1462 (K's Windows canary course).
This is a read-only tracker audit: it changes no status, folder or metadata.

## Closeout (2026-12-08)

Verified on main `41a34fe0b` with this lane's test-only commits. [[BPR-1462]]
ran K's canary course on Windows, which was the last pending cell; every
dependency is Done. Checks for this closeout: macOS (Apple clang, Git 2.50.1) 3 of 3 at `a6e8b5234`: `git_metadata_harness` (unclassified=0, unchanged-checkouts=46, writes=0, canary pass with the FIFO and fsmonitor controls firing), `review_cycle_git_reader_scale` and `core_review_cycle_manifest`; the Windows rows of
[[BPR-1462]]; `core-only` with its boundary rows; the documentation gate.
The `review_cycle_git_readers` row and the harness's `C5-capture` component
named in the ledger were retired with Review Cycles ([[BPR-2308]]); the
readers, the harness's C1–C6 and the scale row remain. RFC-BPR-0083 moves to
`Auto-Verified`; its dependency RFC-BPR-0054 is `Auto-Verified`. Q3 was never
asked, because no candidate reached it.
