---
schema: "implement-rfc.card.v1"
id: "BPR-2631"
title: "Reduce the space used by macOS Debug test builds"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2631--BPR-2631--e22575432c13.json","kind":"tooling"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"1402794afb74dd8f1b13dc8c5f52ee0fae3cf2a3","evidence":{"kind":"observation","detail":"Measured three live builds read-only. Debug test executables occupied 47.11, 46.62 and 39.42 GB. The main build repeated the static composition in 144 executables using 34.14 GB. See Measurements."}},{"criterion":"AC2","outcome":"pass","revision":"1402794afb74dd8f1b13dc8c5f52ee0fae3cf2a3","evidence":{"kind":"observation","detail":"All 143 affected Debug drivers loaded one library. The app retained static composition. Opt-out, tests-disabled and repeated Release configurations used static linking. Release configuration inputs excluded the option even when requested."}},{"criterion":"AC3","outcome":"pass","revision":"1402794afb74dd8f1b13dc8c5f52ee0fae3cf2a3","evidence":{"kind":"observation","detail":"Ten fresh targets fell from 2.386 GB to 0.280 GB including the library. All ten courses passed after fixture setup. The 143 matching outputs fell from 33.88 GB to 0.402 GB. Linkage, isolation, app symbols, architecture, caches, documentation and 88 documentation tests passed."}}]
---

# Reduce the space used by macOS Debug test builds

The owner's concurrent worktrees have reached 40–72 GB apiece. The Mac
has twice run down to 1 GB free or less. Keep all existing build trees
read-only. Work on a separate branch and check free space before building.

## Acceptance

- AC1. Measure the largest directories and identify the outputs responsible.
- AC2. Reduce the default output while preserving test coverage and packaging.
- AC3. Compare sizes on a fresh build for the same targets and run focused checks.

## Measurements on macOS arm64

Logical decimal GB, 2026-12-15. I read the three existing trees with
`du -Ahd 2 build`, `du -Ahd 1 build/dev/tests` and file sizes, without
building in them. For the executable totals I counted regular executable
files under `dev/tests` and skipped symlinks.

| Tree | Entire build | dev | dev/tests | dev/test executables |
|---|---:|---:|---:|---:|
| Main checkout | 69.76 | 60.12 | 51.95 | 47.11 |
| Release worktree | 72.17 | 59.07 | 51.31 | 46.62 |
| Other development worktree | 42.40 | 42.40 | 40.57 | 39.42 |

In the main checkout, Debug objects accounted for 7.99 GB and static
archives for 3.88 GB across the whole preset. Its test executables
contained 31.82 GB of Mach-O `__LINKEDIT` data and 15.01 GB of `__TEXT`.
For example, `size -m` on `setup_destination_public_path` showed 180 MB
of link metadata in a 263 MB executable. The link commands in
`build.ninja` pulled the same static composition and its dependencies into
144 executables totalling 34.14 GB. The other development tree already
had `-Wl,-S` and still spent 39.42 GB on test executables.

### Controlled comparison

I started with 21 GiB free in a new worktree, capped compilation and linking
at six and two jobs and set a watchdog to stop below 8 GiB free.
I built the same ten `dev` targets before the change and relinked them with
the default after the change. The following reproduces the comparison in
a disposable tree. Run once with `OFF`, then with `ON`, and include the
shared library in the second measurement.

```sh
cmake --preset dev -DBPR_SHARE_TEST_COMPOSITION=OFF
cmake --build --preset dev --target \
    test_setup_destination_public_path test_profile_multi_window_public_path \
    test_account_setup_public_path test_commit_filter_public_path \
    test_local_comments_composition_public_path test_review_tour_composition_public_path \
    test_personal_discovery_public_path test_better_pull_review_about_composition \
    test_device_binding_restart test_label_publication_recovery
du -Ahd 1 build/dev
```

| Output | Static | Shared |
|---|---:|---:|
| Ten executables and their test-only dylib | 2,385,827,744 bytes | 279,734,704 bytes |
| Whole dev tree for these targets, including dependencies | 10,032,854,804 bytes | 7,926,865,735 bytes |

### All affected targets

The current graph had 143 matching executables in the main checkout's
existing build. Those files totalled 33,883,344,816 bytes. I built all
143 on the branch in batches, discarding only my own intermediate test
objects between batches. The new executables totalled 137,603,616 bytes
plus one 264,204,032-byte library. The difference was 33.48 GB (98.8%)
for those files. This compares matching outputs across two trees. The
ten-target measurement above controls for source and build location.
Neither measurement assumes the other presets shrink.

`otool -L` confirmed the library in all 143 drivers and its absence from
the app. The live mutation verifier passed on those 143, the library and
its positive control. The linkage test also rejected the static app used
as the driver and the old manifest missing the library. All ten focused
CTest courses passed. The first tour run lacked `test_scoped_writing_agent`
and passed after building that fixture. The architecture gate initially
lacked its pinned engine in the new worktree and passed with the same
locked cpp-architecture-rules payload as main. The scratch builds were
removed after verification. No existing build tree was changed.
