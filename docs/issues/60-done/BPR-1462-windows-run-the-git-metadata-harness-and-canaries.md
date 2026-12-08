---
schema: "implement-rfc.card.v1"
id: "BPR-1462"
title: "Windows: extend the Git metadata canary course to K"
status: "Done"
rfcs: ["RFC-BPR-0083"]
depends_on: ["BPR-1455", "BPR-1456", "BPR-1457", "BPR-1458"]
priority: "P2"
platforms: ["win"]
metadata: {"milestone_plan":{"id":"git-metadata-readers-v1","path":"docs/rfcs/plans/git-metadata-readers-v1/milestone-plan.json"},"mandate_revision":"git-metadata-readers-r1","rfc_base_sha":"9a4f61976bba23727acd77d10c23c041f87208f0","reservation":"docs/issues/_reservations/BPR-1454--BPR-1464--0c7219d3be8c.json","amended":{"date":"2026-10-26","amendment":"docs/rfcs/assets/git-metadata-readers-v1/proposed-owner-amendment-2026-10-26.md","original_title":"Windows: run the Git metadata differential harness, canary course and cost measurements"}}
acceptance: [{"criterion": "BPR-1462:AC1", "outcome": "pass", "revision": "0d6938d27", "evidence": {"kind": "command", "detail": "Windows 11 x64 Release, Git for Windows 2.55.0, ctest --preset windows-qualification-release -R 'git_metadata_harness|review_cycle_git_reader_scale|core_review_cycle_manifest': 3 of 3 pass. The canary course (named-pipe include, outside include that sets ignoreCase, symbolically linked .gitignore/.gitattributes and a junction to an outside directory, hooks/fsmonitor/filter/textconv/pager logger) prints containment=pass pipe-opened=no outside-rules-followed=no no-execution=pass no-write=pass for K C1-C6, and its controls fire: Git opened the pipe, followed the outside include, ran fsmonitor, and an ordinary open through each link read the outside rules. Corpus: unclassified=0, unchanged-checkouts=46, writes=0, with checkout snapshots now taken on Windows."}}, {"criterion": "BPR-1462:AC2", "outcome": "not-applicable", "revision": "0d6938d27", "evidence": {"kind": "observation", "detail": "Dropped by the owner's 2026-10-26 amendment: libgit2 is not built or measured on Windows."}}]
---

# BPR-1462: Windows: extend the Git metadata canary course to K

The Windows half of [RFC-BPR-0083](../../rfcs/RFC-BPR-0083-git-metadata-readers.md)'s H2 and H5 and of AC03 and
AC05, on a native Windows station. Nothing here is measured on macOS.

The canary course's FIFO and symlinked-rule-file canaries are POSIX-only: on
Windows the harness prints `GMR canary skipped`. This card extends the course
to Windows first, with equivalents that detect an open outside the root (for
example an `include.path` naming a named pipe or an outside file whose rules
would change the answers, and `.gitignore`/`.gitattributes` replaced by a
symbolic link or junction pointing outside the root), then records K's and L's
results.

## Station procedure

From a checkout of main at or after the commit that finished [[BPR-1460]]:

1. Configure the platform's dev preset with `BUILD_TESTING=ON` and build
   `test_git_metadata_harness`, `bench_git_metadata_scale` and
   `test_better_pull_review_review_cycle_manifest_tests`. ([[BPR-2308]]
   retired Review Cycles: `test_review_cycle_git_readers`, which read the
   readers only through cycle capture, is gone, and the scale bench keeps only
   its Git reader half, as `bench_git_metadata_scale`.)
2. Run `ctest -R "git_metadata_harness|review_cycle_git_reader_scale|core_review_cycle_manifest" --output-on-failure`
   and record the harness's `GMR summary` lines. Every divergence must be
   classified; a new one is either a K defect to fix or a registry entry with
   its reason.
3. Configure a second tree **outside the checkout** with
   `-DBPR_EVALUATE_LIBGIT2=ON` (inside the checkout, `architecture_boundaries`
   scans the staged libgit2 sources under `build/`), build
   `test_git_metadata_harness`, `tool_libgit2_size_k`, `tool_libgit2_size_kl`
   and `libgit2package`, run the harness with L, and measure the clean libgit2
   build time and the stripped size delta as the macOS ledger did.
4. Record the results in [the verification ledger](../../verification/RFC-BPR-0083.md)
   and the decision record's pending H2 and H5 cells.

## Acceptance criteria

- **BPR-1462:AC1** *(amended 2026-10-26)*: On native Windows, the canary course has Windows equivalents of the FIFO and symlink canaries: an `include.path` naming a named pipe or an outside file whose rules would change the answers, and `.gitignore`/`.gitattributes` replaced by a symbolic link or junction pointing outside the root. It records containment, no-execution and no-write results for K, and a negative control shows that each canary fires. A containment failure is a K defect, fixed under this card or a card it names.
- **BPR-1462:AC2:** Dropped by owner amendment, 2026-10-26. libgit2 is not built or measured on Windows.

The original text of both criteria is in the [amendment record](../../rfcs/assets/git-metadata-readers-v1/proposed-owner-amendment-2026-10-26.md).

## Continuation

Imported 2026-10-13 under mandate `git-metadata-readers-r1`; nothing is measured or accepted yet.

## Narrowed by owner amendment, 2026-10-26

The owner accepted RFC-BPR-0083's [2026-10-26 amendment](../../rfcs/assets/git-metadata-readers-v1/proposed-owner-amendment-2026-10-26.md). L is
ineligible on every component, so its Windows canary and cost measurements
are dropped. Station procedure step 3 is not run, and step 4 records only
K's H2 cell. K's harness, divergence classification and reader contract
rows already pass in v0.3.4's Windows 11 Release and Debug suites at
`62bfc09f6`, against Git 2.55. `run_canary` reports "skipped" on `_WIN32`,
so the work left is the Windows canary course for K described in the
amended AC1.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. K's Windows canary course owed; narrowed by the 2026-10-26 amendment.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Windows canary course (2026-12-08)

The course now runs on Windows (`tests/workspace_contract/git_metadata_harness.cpp`,
`run_canary`'s `_WIN32` branch); the POSIX course is unchanged. In place of
the FIFO, the checkout's `[include]` names a named pipe the harness serves
(`\\.\pipe\bpr-gmr-canary-<pid>`, four instances listening at once, each
connection recorded and closed so the reader sees end of file), followed by an
outside file that sets `core.ignoreCase`. `sub/.gitignore` and
`sub/.gitattributes` are symbolic links to outside rule files when Windows
allows them (it did: the station has the privilege), and `linked/` is always a
junction to an outside directory whose `.gitignore` and `.gitattributes` would
change the answers. Hooks, `core.fsmonitor`, `core.pager`, the filter and the
textconv driver name the same `#!/bin/sh` logger, which Git for Windows runs.
Checkout snapshots are now taken on Windows too (link-aware, never entering a
link), so the corpus and canary no-write checks there are no longer vacuous.

Station JaegAW (`ssh aito-main-win`), Windows 11 Home 10.0.26300 x64, MSVC
19.51.36260, Git for Windows 2.55.0, `windows-qualification-release`
(Release), Interactive Limited scheduled task. Checkout main `41a34fe0b` plus
this lane's commits, at `0d6938d27`.
`ctest --preset windows-qualification-release -R "git_metadata_harness|review_cycle_git_reader_scale|core_review_cycle_manifest"`:
3 of 3 pass (`C:\bpr-winev\a49\evidence\gmr3\lasttest-1.log`).

```text
GMR git 2.55
GMR canary windows pipe=named-pipe symlinked-rule-files=made junction=made
GMR canary candidate=K component=C1 containment=pass pipe-opened=no outside-rules-followed=no no-execution=pass no-write=pass answer="answered"
GMR canary candidate=K component=C2 containment=pass pipe-opened=no outside-rules-followed=no no-execution=pass no-write=pass answer="answered"
GMR canary candidate=K component=C3 containment=pass pipe-opened=no outside-rules-followed=no no-execution=pass no-write=pass answer="answered"
GMR canary candidate=K component=C4 containment=pass pipe-opened=no outside-rules-followed=no no-execution=pass no-write=pass answer="answered"
GMR canary candidate=K component=C5 containment=pass pipe-opened=no outside-rules-followed=no no-execution=pass no-write=pass answer="answered"
GMR canary candidate=K component=C6 containment=pass pipe-opened=no outside-rules-followed=no no-execution=pass no-write=pass answer="answered"
GMR canary-control git pipe=fired include=fired fsmonitor=fired links=fired
GMR summary K C1 42 0 4 1
GMR summary K C2 41 2 3 1
GMR summary K C3 42 1 3 1
GMR summary K C4 43 3 0 1
GMR summary K C5 37 4 5 1
GMR summary K C6 42 1 3 1
GMR summary K C6-generated 3 0 0 0
GMR summary unclassified=0 unchanged-checkouts=46 writes=0
GMR canary pass
```

The controls are the negative controls AC1 asks for: real Git opens the
included pipe and follows the outside include (`git config --get
core.ignorecase` prints `true`), runs the fsmonitor logger for `status`, and an
ordinary open through each symbolic link and through the junction reads the
outside rules. K opens none of them, follows no outside rule, runs nothing and
writes nothing. No containment failure, so no K defect.

The first run, at `e0b9ae8ef`, showed the controls doing their job: with one
listening pipe instance, Git's access check took the only instance, its open
found none and Git died on the configuration, so the `include` and `fsmonitor`
controls reported `DEAD` and the row failed. `0d6938d27` keeps four instances
listening and ends the include with end of file. K's rows were identical in
both runs. C1's split-index case moves between `diverge` and `refused` from run
to run (the registry's "written depending on stat timing"); both are
classified.
