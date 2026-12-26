# RFC-BPR-0080 hash evaluation

This is the committed report [RFC-BPR-0080](../rfcs/RFC-BPR-0080-hashing-replacement.md)
AC01 asks for. [[BPR-1446]] produced it on macOS arm64. Immutable
RFC_BASE_SHA: `5620a9f15a391dde7750112294f7562f2f64a32f`. The harness is
`tests/hash_evaluation` at the revision each raw file names; how to run it is
in [Build and Test](../development/build-and-test-reference.md#hash-evaluation).
Linux x64 ran on 2026-12-07 ([[BPR-1449]]; see
[Linux x64](#linux-x64-bpr-1449-2026-12-07)) and Windows x64 on 2026-12-08
([[BPR-1448]]; see [Windows x64](#windows-x64-bpr-1448-2026-12-08)).

## Owner answers

| Question | Answer | Date |
|---|---|---|
| Which libraries may core link? | "Core may link only the owner-approved pinned, pure (no I/O, threads, clocks or globals) libraries: glaze, utf8proc, zlib and fmt" (root `AGENTS.md`) | 2026-10-13 |
| Q1: add sha1collisiondetection (MIT) to core's approved libraries? | Accept | 2026-10-13 |
| Q2: add HACL*'s generated SHA-2 C (MIT) to core's approved libraries? | Accept | 2026-10-13 |
| Waive the idle-machine condition for the macOS speed measurements | Accept ("the loaded macOS speed measurements are accepted for the adopt rules") | 2026-10-13 |
| Amendment: the collision requirement is met by detection on raw byte streams plus the same library at every object-ID path, shown by inspection and test | Accept ("A Git-header collision vector is not required") | 2026-10-13 |
| Q3: Use the system libcrypto for feedback on Linux? | Accept ([[BPR-1449]], attended handback 16) | 2026-12-12 |

## Decisions

| Component | Decision | Evidence |
|---|---|---|
| sha1collisiondetection | **Adopt** for Git SHA-1 identities and verification | Q1 and the raw collision amendment accepted. Known answers, object sweeps and refusal paths pass. W1–W3 beat the original core on macOS, Windows and Linux. |
| HACL* generated SHA-2 | **Adopt** as the portable SHA-256 backend | Q2 accepted. The allocation-free block wrapper preserves all SHA-256 bytes. W1–W3 pass the 0.9x rule on macOS and Linux. Portable Windows measured 0.84x to 0.86x. The owner directly selected HACL as the native backends' fallback in r4. |
| CommonCrypto | **Adopt** for core SHA-256 and the macOS feedback worker | The owner selected the core backend in r4. The host port passed the original 3x floor at 7.11x to 8.54x on bulk inputs and moved all 8.04 MB of the first 10k feedback observation's hashing to the worker. |
| CNG | **Adopt** for Windows core SHA-256 and use it through the existing feedback worker port | The owner selected the core backend in r4. The station measured 2.01x to 2.08x the portable path for bulk inputs. The first 10k feedback observation uses worker-supplied digests. |
| System libcrypto | **Adopt** for Linux feedback worker SHA-256 | Q3 accepted. Bulk throughput was 1.74x to 2.21x the portable core on the station without SHA extensions. Product tracing observed the EVP calls on the worker. |
| `QCryptographicHash` for identities and bulk hashing | **Reject** | SHA-1 lacks collision detection. SHA-256 ran at 0.52x to 0.71x of the original core on macOS and behind the platform comparison arms on Windows and Linux. The pack reader retains its checksum use. |
| First-party hash controls | **Reject** for product use | Whole-block SHA-1 lacks collision detection. Q1 selected the detecting library and made the first-party fallback card inapplicable. Q2 and r4 select the portable and native SHA-256 replacements. |

The candidate screening in the RFC records the library and capability fit
for the other proposals. The historical evaluation records below retain
the thresholds, samples and decisions as the evidence arrived.

## Stations and builds

| Station | Result |
|---|---|
| macOS arm64 | Apple M4 Pro, 14 logical CPUs, `hw.optional.arm.FEAT_SHA1`, `FEAT_SHA256`, `FEAT_SHA512` and `FEAT_SHA3` all 1; macOS 26.6.2 (25G83); Apple clang 21.0.0 (clang-2100.1.1.101); CMake `Release` (`-O3 -DNDEBUG`), tests on, pinned Qt 6.11.2; Git 2.50.1 (Apple Git-155). Measured. |
| macOS x86_64 slice | Correctness only, as the RFC asks: the harness built for `x86_64` (`core-only` preset, `Release`, no Qt arm) and run under Rosetta 2 on the same Mac. Known answers, chunking, the seeded differential, the collision inputs and Git identities in both formats: zero mismatches; collision results identical ([raw](RFC-BPR-0080/macos-x86_64-rosetta-correctness.json)). |
| Windows x64 | Intel i9-10900KF (Comet Lake), 20 logical CPUs, CPUID without SHA extensions (AVX2, AVX, SSSE3, BMI1/2 present); Windows 11 Home 10.0.26300; MSVC 19.51.36260, Windows SDK 10.0.26100.0, CMake 4.4.2 with the Visual Studio 18 generator, `Release` (`/O2 /Ob2 /DNDEBUG`), tests on, pinned Qt 6.12.1; Git for Windows 2.55.0; Python 3.14.6. Measured at `0d6938d27` and `1c707b0cd` ([[BPR-1448]]). The same PC as the Linux station, measured natively. |
| Linux x64 | Intel i9-10900KF (Comet Lake), 20 logical CPUs, `/proc/cpuinfo` without `sha_ni` (AVX2, AVX, SSSE3, BMI1/2 present); Ubuntu 26.04 LTS under WSL2 (kernel 6.18.33.2-microsoft-standard-WSL2) on the Windows 11 station; GCC 15.2.0; CMake `Release` (`-O3 -DNDEBUG`), tests on, pinned Qt 6.12.1; system OpenSSL 3.5.5; Git 2.53.0. Measured at `0ab3df682` ([[BPR-1449]]). |

**The machine was not idle.** Other agents were building on the same Mac
throughout: the one-minute load average stayed between about 45 and 155 on 14
logical CPUs, so the RFC's idle-machine condition could not be met. Wall-clock
times mostly measured descheduling (a 64 MiB core SHA-1 took 3.7 s of wall time
for 0.41 s of CPU). The throughput tables therefore use each run's **thread CPU
time**, with the thread at user-interactive QoS so it stays on a performance
core, arms interleaved within each run, one warm-up, and the median of 7. The
wall-clock medians are in the raw file. Absolute rates are below the RFC's
grounding table, which used Homebrew clang 23 and best-of-5 runs; the decisions
rest on ratios measured side by side in two runs, and the narrowest margin is
HACL*'s 1.18x against a 0.9x rule. On 2026-10-13 the owner waived the idle condition for these macOS rows and
accepted the loaded measurements for the adopt rules.

## Correctness gate

Zero mismatches for every implementation in every row. Each arm is compared
with the published answer (known answers) or with the current core
implementation (everything else), and the core implementation is in turn
compared with CommonCrypto.

Run at `d9bfa436b` ([raw](RFC-BPR-0080/macos-arm64-correctness.json)). SHA-1
arms: core, first-party-block (the control arm), sha1dc, CommonCrypto, Qt.
SHA-256 arms: core, HACL*, CommonCrypto, Qt.

| Row | Inputs | Cases per arm | Mismatches |
|---|---|---|---|
| Known answers (`kat`) | NIST CAVP byte-oriented `SHA1` and `SHA256` `ShortMsg` (65) and `LongMsg` (64), the 100 `Monte` checkpoints of 1,000 chained digests each, and the four FIPS 180-4 examples per algorithm | 233 per algorithm | 0 |
| Chunking | Lengths 0 to 130, 1,000 and 1 MiB; every two-update split of 200 bytes with an empty update between; 1 MiB + 17 bytes in uneven chunks (1 to 65,537 bytes) | 335 per algorithm, plus 133 core-against-CommonCrypto | 0 |
| Seeded differential (seed 20261013) | 2,304 inputs per algorithm: every length 0 to 300, 2,000 random lengths up to 1 MiB, then 16, 64 and 256 MiB; 1.42 GB per algorithm. Each arm hashes each input in one update and in seeded random chunks | 4,608 per algorithm, plus 2,304 core-against-CommonCrypto | 0 |
| Git blob identities | 55 seeded files, 0 bytes to 256 MiB (308.6 MB), against `git hash-object` in a SHA-1 and a SHA-256 repository | 55 per format | 0 |
| Git trees and commits | The same files in nested folders: `write-tree`, `mktree` from its listing (same identity), and two `commit-tree` commits; then every object of each repository (55 blobs, 21 trees, 2 commits) | 78 per format | 0 |
| This repository, SHA-1 | Every object in the object store (`git cat-file --batch-all-objects --batch`; a superset of every reachable object), `main` at `78b03113f`: 106,013 objects, 2.33 GB (35,293 blobs, 61,707 trees, 9,003 commits, 10 tags) | 106,013 | 0; sha1dc detections 0 |
| This repository, SHA-256 | `main`'s history converted by `fast-export`/`fast-import` into a SHA-256 repository: 93,019 objects, 2.02 GB (33,326 blobs, 52,397 trees, 7,296 commits) | 93,019 | 0 |

The existing `core_sha256` and `core_git_objects` rows test the core
implementations, which this evaluation does not change. The digest-using rows
BPR-1358 named exercise the product's hash; they run against a candidate only
when an adoption card puts it in core.

## Collision inputs

`bench_hash_evaluation collision` over the test files in the pinned
sha1collisiondetection archive (`hash_evaluation_collisions` runs the same as
a row):

| Input | Plain SHA-1 (core) | sha1dc, raw bytes | Hashed as a Git blob |
|---|---|---|---|
| SHAttered (`shattered-1.pdf`, `shattered-2.pdf`, 422,435 bytes each, different contents) | Both `38762cf7f55934b34d179ae6a4c80cadccbb7f0a`: collides | Detected in both; the digest beside it equals plain SHA-1 | Different identities (`ba9aaa14…`, `b621eecc…`); not detected |
| SHA-mbles (`sha-mbles-1.bin`, `sha-mbles-2.bin`, 640 bytes each) | Both `8ac60ba76f1999a1ab70223f225aefdc78d4ddc0`: collides | Detected in both; digest equals plain SHA-1 | Different identities (`5a7c30e9…`, `fe391784…`); not detected |
| `sha1_reducedsha_coll.bin` (128 bytes, a reduced-round collision) | — | Not detected as Git configures sha1dc; detected with reduced-round detection on | — |

The repository sweep above detected nothing: zero sha1dc detections across
all 106,013 objects.

**Finding before the owner amended AC03.** A Git identity hashes `<type> <size>\0` before the
content, which moves the colliding blocks off their 64-byte boundaries and
changes the chaining value they were built for. So neither public pair
collides as a Git object, and sha1dc rightly detects neither there; Git
itself stores both PDFs as two distinct blobs. AC03 asks that every collision
input be refused at core identity construction, host blob verification,
transport verification and Review Cycle publication. Those four points all
hash Git objects, so the public vectors can exercise refusal only at the
stream and one-shot SHA-1 level. Demonstrating the four object-level points
needs a collision built with a Git object header as its prefix, which no
pinned archive supplies, or an amendment that accepts stream-level refusal
plus proof that every identity path goes through the detecting stream. This
is recorded for [[BPR-1450]]. It does not change what this evaluation
measured, but it means a Q1 Accept alone cannot satisfy the RFC's sha1dc
adopt rule as written: adoption also needs that amendment or such a vector.

## Throughput

Two runs, each the median of 7 after a warm-up, arms interleaved within each
run, in thread CPU time (see "The machine was not idle" above). Run 2 is at
`3f9e45980`, where the candidate libraries are built hardened like the core
([raw](RFC-BPR-0080/macos-arm64-throughput-run2.json)); run 1 is at `40870b777`,
before that change ([raw](RFC-BPR-0080/macos-arm64-throughput-run1.json)). W1 is
64 MiB in one update; W2 is 20,015 separate digests of 400 bytes (BPR-1349's
10k body shape); W3 is 1, 16 and 256 MiB in 64 KiB updates. MB is 10^6 bytes.

Ratios to the current core implementation across W1 to W3, from the medians
and, as a check against load that changed during a run, the median of each
run's own ratio (the arms of one run execute back to back):

| Arm | Rule | Run 2, medians | Run 2, per-run | Run 1, medians | Run 1, per-run |
|---|---|---|---|---|---|
| sha1dc against core SHA-1 | at least 1.0x | 2.55x to 2.96x | 2.58x to 2.87x | 2.06x to 3.03x | 2.06x to 2.80x |
| First-party block SHA-1 (control) | — | 1.56x to 1.76x | 1.43x to 1.72x | 1.45x to 1.95x | 1.45x to 1.95x |
| HACL* against core SHA-256 | at least 0.9x | 1.18x to 1.48x | 1.31x to 1.48x | 1.32x to 1.71x | 1.33x to 1.77x |
| CommonCrypto SHA-256, 1 MiB or more | at least 3x | 7.11x to 8.54x | 7.10x to 7.83x | 7.35x to 9.56x | 7.39x to 9.07x |
| `QCryptographicHash` SHA-256 | — | 0.52x to 0.63x | 0.55x to 0.62x | 0.56x to 0.71x | 0.56x to 0.70x |

Wall-clock ratios are in the raw files and are not used: a wall-clock run here
mostly measured how long the thread waited for a core, which differs from arm
to arm within a run (for example HACL* at W3 1 MiB in run 1 is 0.77x by
wall-clock medians, 1.40x by thread CPU time and 1.03x by the per-run wall
ratio).

Run 2 in full: median MB/s, ratio to core, and the run spread
((max − min) / median):

**SHA-1** — median MB/s over thread CPU time, ratio to core, and the run spread ((max − min) / median):

| Workload | core | first-party block (control) | sha1dc | CommonCrypto | QCryptographicHash |
|---|---|---|---|---|---|
| W1: 64 MiB, one update | 243 (1.00x; 14%) | 403 (1.66x; 21%) | 629 (2.59x; 11%) | 2,581 (10.64x; 16%) | 960 (3.96x; 17%) |
| W2: 20,015 bodies of 400 B | 199 (1.00x; 36%, 40.3 ms) | 310 (1.56x; 34%, 25.9 ms) | 588 (2.96x; 48%, 13.6 ms) | 1,083 (5.45x; 34%, 7.4 ms) | 884 (4.45x; 45%, 9.1 ms) |
| W3: 1 MiB | 280 (1.00x; 31%) | 476 (1.70x; 1%) | 727 (2.59x; 4%) | 2,952 (10.54x; 1%) | 1,095 (3.91x; 1%) |
| W3: 16 MiB | 228 (1.00x; 31%) | 364 (1.60x; 29%) | 582 (2.55x; 31%) | 2,959 (12.97x; 27%) | 912 (4.00x; 21%) |
| W3: 256 MiB | 230 (1.00x; 8%) | 404 (1.76x; 18%) | 631 (2.74x; 21%) | 2,819 (12.26x; 15%) | 956 (4.16x; 8%) |

**SHA-256** — median MB/s over thread CPU time, ratio to core, and the run spread ((max − min) / median):

| Workload | core | HACL* | CommonCrypto | QCryptographicHash |
|---|---|---|---|---|
| W1: 64 MiB, one update | 333 (1.00x; 22%) | 494 (1.48x; 17%) | 2,842 (8.54x; 24%) | 211 (0.63x; 5%) |
| W2: 20,015 bodies of 400 B | 332 (1.00x; 69%, 24.1 ms) | 393 (1.18x; 27%, 20.4 ms) | 2,390 (7.19x; 75%, 3.3 ms) | 185 (0.56x; 27%, 43.4 ms) |
| W3: 1 MiB | 405 (1.00x; 22%) | 516 (1.27x; 54%) | 2,879 (7.11x; 46%) | 218 (0.54x; 26%) |
| W3: 16 MiB | 356 (1.00x; 29%) | 491 (1.38x; 45%) | 2,826 (7.93x; 20%) | 186 (0.52x; 25%) |
| W3: 256 MiB | 354 (1.00x; 9%) | 475 (1.34x; 8%) | 2,764 (7.81x; 12%) | 201 (0.57x; 7%) |

W2 is the hashing part of a first observation at 10k: 24.1 ms of core SHA-256
against 3.3 ms through CommonCrypto in run 2 (27.9 ms against 3.5 ms in run 1).

## Window-thread baseline

`application_feedback_counter_costs` in the same tree, first observation
(`observe_cold`), wall clock as the row measures it, under the load described
above:

| Run | Workload | Bodies hashed | Median | Least | Most |
|---|---|---|---|---|---|
| 2 (`3f9e45980`) | 1k | 2,015 | 4.40 ms | 4.31 ms | 5.07 ms |
| 2 | 10k | 20,015 | 44.7 ms | 44.3 ms | 55.6 ms |
| 1 (`40870b777`) | 1k | 2,015 | 4.35 ms | 4.27 ms | 5.07 ms |
| 1 | 10k | 20,015 | 123.4 ms | 43.4 ms | 253.0 ms |

The two end-to-end rows ran under load at `6b0c7fb15` (main plus this
evaluation, which changes no product code) in the same Release tree, `-j1`:

| Row | Result | Raw |
|---|---|---|
| `application_first_tab_comparison` | Passed (`FirstTabExact`): connect 103 ms, paged review and Git load 2,681 ms, base 1,710 ms, head 1,662 ms, file 2,210 ms; longest pulse 51 ms | [first-tab](RFC-BPR-0080/macos-arm64-first-tab-comparison.json) |
| `application_large_review_responsiveness` | **Failed twice, on main's own behavior:** "Down from a line out of view did not reveal the next" (`keyboard_line_reveal` expired at the 90 s course clock). Every phase before it was measured: composition 1,223 ms, main to home render 1,230 ms, largest wheel event 88 ms, no input-budget failure | [responsiveness](RFC-BPR-0080/macos-arm64-large-review-responsiveness.json) |

The responsiveness failure is keyboard navigation in the comparison, not
hashing; this branch touches no product code, so it is main's state at
`6b0c7fb15` and is reported for its owner. Run 1's 10k spread above is far
wider than the 10 ms the host-port rule is about, and every row shares a
loaded machine, so these record the rows rather than set the baseline for that
rule. W2 above puts the hashing inside the 10k first
observation at about 24 to 28 ms of CPU. [[BPR-1447]] measures before and after
in one session on one tree, with Review Cycle capture and export of a 16 MiB
file and a syntax request for a 16 MiB document: a baseline taken in a
different session could not show a 10 ms change. This evaluation changes no product code, so no row can have regressed.

## Library fit

What the built static libraries import and export (`nm` on the Release
objects), against the purity bar: no I/O, threads, clocks or mutable
globals.

| | sha1collisiondetection | HACL* `Hacl_Hash_SHA2` |
|---|---|---|
| Pinned source | `cr-marcstevens/sha1collisiondetection` `a06f1adbe5522f3c939cd6a3f13d5ec7f4c1a988` (codeload tarball, 787,039 bytes, SHA-256 `b9c89e19…1729`) | `hacl-star/hacl-star` `504c2987452f87fe44bce9b9f12e19d6e051761f` (codeload tarball, 10,228,408 bytes, SHA-256 `e32f7add…c52c`), `dist/gcc-compatible` (`msvc-compatible` for MSVC) |
| Licence | MIT (`LICENSE.txt`, SHA-256 `9daac99c…c83d`) | MIT (`dist/LICENSE.txt`, SHA-256 `998ce04f…d78c`) |
| Compiled sources | `lib/sha1.c`, `lib/ubc_check.c` (2,283 lines of C) | `Hacl_Hash_SHA2.c` (SHA-224/256/384/512; only SHA-256 is called) |
| Imports | `memcpy`; `abort`, from a `switch` default for a step index that cannot occur | `memcpy`, `malloc`, `calloc`, `free` (only its streaming API allocates; the block-level calls used here do not), and the compiler's stack-protector and fortify symbols |
| Headers it needs | `<stddef.h>`, `<stdint.h>`, `<stdlib.h>`, `<string.h>` through `SHA1DC_NO_STANDARD_INCLUDES`, as Git builds it | KaRaMeL's `krml` headers, which include `<stdio.h>` and `<stdlib.h>`; no I/O function is referenced |
| Globals | `sha1_dvs`, the disturbance-vector table: exported and not declared `const`, though nothing writes it | Constant tables only |
| State | All in the caller's `SHA1_CTX` (2,400 bytes) | All in the caller's 8 words |
| Exported names | Unprefixed: `SHA1DCInit`, `SHA1DCUpdate`, `SHA1DCFinal`, `ubc_check`, `sha1_dvs`, … (11) | `Hacl_`-prefixed (43) |
| API notes | `SHA1DCFinal` returns nonzero on detection; Git's configuration (`SHA1DC_INIT_SAFE_HASH_DEFAULT=0`) keeps the digest plain SHA-1 | The allocation-free calls are in `internal/Hacl_Hash_SHA2.h`, not the public header, and take the input through a non-`const` pointer they never write; a 32-bit length per call |
| Acceleration | None | None |

The wrappers are in `tests/hash_evaluation/hash_arms.cpp`. The HACL* wrapper
keeps the core `sha256_stream` shape (eight state words, one 64-byte block,
a byte count) and calls `Hacl_Hash_SHA2_sha256_update_nblocks`,
`_update_last` and `_finish`, so a stream never allocates: the RFC's
`noexcept` stream condition holds for that shape.

## Host port

[[BPR-1447]] built the first host-port site: the feedback classifier's body
digests. The window read host digests a fetched snapshot's feedback bodies
through `application::body_digest_port` on the GitHub provider's effect
worker, before the snapshot is posted to the decision lane. The digests travel
with the snapshot, and the core uses a supplied digest instead of hashing.
The backend is CommonCrypto on macOS and the core's SHA-256 elsewhere until
[[BPR-1448]] and [[BPR-1449]]. `application_body_digest_port` checks every
backend against the core for the FIPS answers, every length from 0 to 200,
block and 1 MiB edges and seeded inputs. It also checks that a snapshot with
supplied digests gives the same units and counts as one the core hashes,
with no body hashed by the core, and that a missing or mismatched digest
falls back to the core.

Release tree, `-j1`, each row twice on the claim commit `a17294297` (before)
and with the port (after), loaded machine (1-minute load in brackets).
`application_feedback_counter_costs`, medians, with least and most in brackets:

| Phase | Workload | Before | After | Core hashed on the window thread |
|---|---|---|---|---|
| `observe_cold`, no digests (as before) | 1k | 3.41 / 3.41 ms [11.9, 3.5] | 3.22 / 3.18 ms [5.4, 1.5] | 2,015 bodies, 805 KB |
| `observe_cold_supplied`, digests from the port | 1k | (no such path) | 1.58 / 1.58 ms | none |
| `observe_cold`, no digests | 10k | 34.1 / 34.5 ms (34.0 to 34.7) | 33.3 / 32.0 ms (31.5 to 34.2) | 20,015 bodies, 8.04 MB |
| `observe_cold_supplied` | 10k | (no such path) | 18.0 / 17.2 ms (17.1 to 19.0) | none |
| `digest_bodies`, core backend, off the window thread | 10k | | 18.6 / 18.1 ms | |
| `digest_bodies`, CommonCrypto, off the window thread | 10k | | 8.2 / 7.5 ms | |
| `digest_bodies`, core / CommonCrypto | 1k | | 1.81 / 1.75 ms, 0.73 / 0.74 ms | |

The end-to-end rows, before | after, ms, runs 1 and 2:

| Row | Load | Result | Phases |
|---|---|---|---|
| `application_first_tab_comparison` | 11.0, 3.5 \| 5.4, 1.5 | passed all four runs | paged load 1194, 1227 \| 1190, 1160; base 668, 636 \| 588, 610; head 615, 655 \| 589, 579; file 814, 783 \| 739, 735 |
| `application_large_review_responsiveness` | 10.3, 3.6 \| 5.1, 1.5 | failed all four runs on main's keyboard reveal ("Down from a line out of view did not reveal the next") | paged load 1250, 1222 \| 1202, 1183; large file selection 555, 565 \| 538, 536; Overview columns 3 / 12 / 0: 3, 3 / 4, 6 / 3, 8 \| 7, 7 / 8, 8 / 7, 8 |

**Decision: adopt on macOS.** The rule's throughput half was already met
(7.11x to 8.54x core on 1 MiB or more, run 2). At this site, CommonCrypto digests the 10k
bodies (about 400 bytes each) 2.4x faster than the core. The site half also
passes on both counts. The first 10k observation's window-thread time falls
by about 15 ms, from 32.0 to 33.3 ms to 17.2 to 18.0 ms, and the 8.04 MB it hashed moves to the
provider's worker, where CommonCrypto takes 7.5 to 8.2 ms. No body is hashed
on the window thread when the snapshot carries digests. Every other phase
is flat or lower, except the Overview column phases, which are 3 to 4 ms
higher after the change in both runs. They read kept tallies only, through
code this change does not touch, so the difference is recorded rather than
explained. Windows and Linux keep the core backend until their stations
measure CNG and libcrypto. The Review Cycle 16 MiB capture and syntax rows
named above are not this site and were not run.

## Adoption work identified during evaluation

- **sha1dc ([[BPR-1450]], after a Q1 Accept).** Link it as its own pinned
  target, refuse a detection everywhere a SHA-1 identity is produced, run the
  existing digest-using rows, and settle the AC03 finding above. Its exported
  non-`const` `sha1_dvs` table and unprefixed names are worth a line in the
  owner's decision: the table is never written, and nothing else in the
  product links sha1dc today. On a Reject, [[BPR-1452]] makes the first-party
  SHA-1 hash whole blocks and the report states the remaining gap.
- **HACL* ([[BPR-1451]], after a Q2 Accept).** Wrap the block-level calls from
  `internal/Hacl_Hash_SHA2.h` exactly as the evaluation does, so the stream
  never allocates, and run the digest-using rows. The streaming API is not
  used, and the `internal/` header is not HACL*'s public API, so a later pin
  update must recheck it.
- **Host port ([[BPR-1447]]).** Built and adopted on macOS for the feedback
  body digests; see "Host port" above.
- **Stations ([[BPR-1448]], [[BPR-1449]]).** Windows ran on 2026-12-08 and
  Linux on 2026-12-07. CNG passed and is in core. The owner accepted Q3 and
  the GitHub adapter gained a Linux host backend on 2026-12-12.
- **Every adoption.** The RFC's packaging (provenance, licence,
  `dependencies.json`, notices, SPDX, corresponding source) and the
  `architecture_boundaries` allow-list change happen only with the owner's
  Accept.

## Conditional SHA-1 fallback disposition — 2026-10-18

[[BPR-1452]] is closed as inapplicable under the existing Q1 **Accept** of
2026-10-13. The authored `adopt-sha1dc` milestone runs only the branch matching
that answer. [[BPR-1450]] already adopted sha1collisiondetection and removed
`src/core/src/sha1.cpp`; current core composition still uses the detecting
wrapper and approved target. The SHA-1 wrapper and public header match
BPR-1450's accepted revision `23c6b345f` byte for byte. The provider's only
change since that revision is removal of "pure" from its approval comment;
its pin, sources and configuration are unchanged.

The original BPR-1452 AC1–AC3 are conditional on Q1 Reject. They are retained
with explicit not-applicable dispositions; no new fallback or fallback test
or timing result is claimed. Historical control-arm rows above retain their
original meaning. [Reconciliation evidence](../issues/_checkpoints/BPR-1452/verification.md)
and the [handoff](../issues/_checkpoints/BPR-1452/continuation.md) bind this
documentation-only closure to the actual source and owner decision.

Documentation impact: no product behavior, API, persistence, build or packaging
change. RFC-BPR-0080 stays In Progress. Windows and Linux station criteria,
conditional Q3 and BPR-1453's full acceptance/package closeout remain pending;
neither the Q1 decision nor this branch disposition supplies missing evidence.
The authored plan and RFC_BASE_SHA remain unchanged.

## Linux x64 (BPR-1449, 2026-12-07)

[[BPR-1449]] ran the same driver on the Linux station, with a system
libcrypto arm added to the harness (`EVP_sha1`/`EVP_sha256` through
`EVP_Digest*`, linked only by `bench_hash_evaluation`; `4ce7d5063`,
`0ab3df682`). The station and build are in
[Stations and builds](#stations-and-builds). The tree was
`qualification-release` reconfigured with `-DBPR_HASH_EVALUATION=ON`.

By then core had adopted both candidates, so on Linux `core` SHA-1 is
sha1collisiondetection ([[BPR-1450]]) and `core` SHA-256 is HACL*
([[BPR-1451]]): Linux has no native backend ([[BPR-1617]]). The first-party
SHA-1 and SHA-256 that the sha1dc and HACL* rules compare against are deleted,
so their Linux rows confirm the adopted code rather than re-decide it. The
first-party whole-block SHA-1 (the control arm) is still in the harness.

**Correctness** ([raw](RFC-BPR-0080/linux-x64-correctness.json), all phases
exit 0, zero mismatches in every row). SHA-1 arms: core, first-party block,
sha1dc, libcrypto, Qt. SHA-256 arms: core, HACL*, libcrypto, Qt.

| Row | Cases per arm | Mismatches |
|---|---|---|
| Known answers (CAVP short, long, Monte, FIPS examples) | 233 per algorithm | 0 |
| Chunking | 335 per algorithm, plus 133 core against libcrypto | 0 |
| Seeded differential (seed 20261013, up to 256 MiB) | 4,608 per algorithm, plus 2,304 core against libcrypto | 0 |
| Git blob identities, trees and commits (`hash-object`, `write-tree`, `mktree`, `commit-tree`) | 55 files (308.6 MB) and 78 objects per format | 0; `mktree` equals `write-tree` in both formats |
| This repository, SHA-1 (every object of the station's clone at `0ab3df682`) | 184,995 objects, 5.40 GB | 0; sha1dc detections 0 |
| This repository, SHA-256 (`main` converted by `fast-export`/`fast-import`) | 184,993 objects, 5.49 GB | 0 |

`ctest -R '^hash_evaluation_'`: known answers, chunking and collisions pass.
The collision inputs give the macOS results: SHAttered and SHA-mbles collide
under plain SHA-1, sha1dc detects all four files and the core refuses them;
as Git blobs neither pair collides; the reduced-round vector needs
reduced-round detection.

**Throughput.** Two runs at `0ab3df682`
([run 1](RFC-BPR-0080/linux-x64-throughput-run1.json),
[run 2](RFC-BPR-0080/linux-x64-throughput-run2.json)), each the median of 7
after a warm-up, arms interleaved, in thread CPU time. WSL's one-minute load
stayed between 0.2 and 1.0 on 20 logical CPUs, but the Windows host was not
idle: another agent was compiling natively on it, which WSL's load average
does not show. Run 1's spreads are wider for that reason. Ratios to core:

| Arm | Rule | Run 2, medians | Run 2, per-run | Run 1, medians | Run 1, per-run |
|---|---|---|---|---|---|
| sha1dc against core SHA-1 (the same library since BPR-1450) | — | 0.99x to 1.14x | 1.02x to 1.14x | 0.78x to 1.07x | 0.86x to 1.05x |
| First-party block SHA-1 (control) | — | 0.51x to 0.58x | 0.52x to 0.57x | 0.52x to 0.66x | 0.51x to 0.66x |
| HACL* against core SHA-256 (the same code on Linux) | at least 0.9x | 1.00x to 1.03x | 1.00x to 1.06x | 0.99x to 1.35x | 0.96x to 1.20x |
| libcrypto SHA-256, 1 MiB or more | at least 0.9x without SHA extensions | 2.02x to 2.07x | 2.03x to 2.08x | 1.74x to 2.21x | 1.61x to 2.07x |
| libcrypto SHA-256, W2 bodies | — | 1.56x | 1.56x | 1.75x | 1.61x |
| libcrypto SHA-1, all workloads | — | 1.86x to 3.07x | 1.86x to 2.95x | 1.15x to 3.13x | 1.37x to 3.08x |
| `QCryptographicHash` SHA-256 | — | 0.69x to 0.74x | 0.69x to 0.72x | 0.66x to 0.82x | 0.68x to 0.83x |

Run 2 in full, median MB/s over thread CPU time, ratio to core, and the run
spread:

| SHA-1 workload | core (sha1dc) | first-party block | sha1dc | libcrypto | QCryptographicHash |
|---|---|---|---|---|---|
| W1: 64 MiB, one update | 386 (1.00x; 30%) | 217 (0.56x; 6%) | 436 (1.13x; 54%) | 1,058 (2.74x; 37%) | 700 (1.82x; 34%) |
| W2: 20,015 bodies of 400 B | 360 (1.00x; 68%, 22.2 ms) | 205 (0.57x; 34%, 39.0 ms) | 400 (1.11x; 58%, 20.0 ms) | 672 (1.86x; 3%, 11.9 ms) | 636 (1.76x; 47%, 12.6 ms) |
| W3: 1 MiB | 479 (1.00x; 78%) | 245 (0.51x; 23%) | 472 (0.99x; 73%) | 1,300 (2.71x; 68%) | 798 (1.67x; 77%) |
| W3: 16 MiB | 401 (1.00x; 32%) | 228 (0.57x; 23%) | 456 (1.14x; 53%) | 1,231 (3.07x; 21%) | 750 (1.87x; 29%) |
| W3: 256 MiB | 397 (1.00x; 21%) | 229 (0.58x; 13%) | 417 (1.05x; 10%) | 1,177 (2.96x; 20%) | 670 (1.69x; 18%) |

| SHA-256 workload | core (HACL*) | HACL* | libcrypto | QCryptographicHash |
|---|---|---|---|---|
| W1: 64 MiB, one update | 272 (1.00x; 27%) | 281 (1.03x; 15%) | 563 (2.07x; 22%) | 202 (0.74x; 31%) |
| W2: 20,015 bodies of 400 B | 262 (1.00x; 2%, 30.6 ms) | 264 (1.01x; 2%, 30.3 ms) | 408 (1.56x; 6%, 19.6 ms) | 185 (0.71x; 4%, 43.2 ms) |
| W3: 1 MiB | 303 (1.00x; 1%) | 303 (1.00x; 4%) | 612 (2.02x; 10%) | 211 (0.70x; 47%) |
| W3: 16 MiB | 300 (1.00x; 68%) | 301 (1.00x; 58%) | 610 (2.03x; 45%) | 209 (0.70x; 58%) |
| W3: 256 MiB | 288 (1.00x; 13%) | 293 (1.02x; 22%) | 584 (2.03x; 20%) | 198 (0.69x; 14%) |

OpenSSL has no SHA-NI to use on this CPU; it runs its AVX2 code. The 2x is
that code against HACL*'s portable C.

**Window thread.** `application_feedback_counter_costs` in the same tree, the
port's core backend (the Linux backend at the time), medians in ms:

| Phase | Workload | Run 2 | Run 1 | Core hashed on the window thread |
|---|---|---|---|---|
| `observe_cold`, no digests | 1k | 7.65 | 8.91 | 2,015 bodies, 805 KB |
| `observe_cold_supplied`, digests from the port | 1k | 6.11 | 5.90 | none |
| `observe_cold`, no digests | 10k | 79.4 | 131.0 | 20,015 bodies, 8.04 MB |
| `observe_cold_supplied` | 10k | 47.5 | 95.3 | none |
| `digest_bodies`, core backend, off the window thread | 10k | 40.2, 40.1 | 54.0, 58.2 | |

**Decisions on Linux.**

- sha1collisiondetection: gate passes, every collision input detected on raw
  streams, the sweep detected nothing. It is the core SHA-1 and hashes 1.5x
  to 2.0x the first-party whole-block SHA-1, the faster of the two
  first-party forms, so the 1.0x rule holds against any first-party SHA-1.
- HACL*: gate passes; it is the core SHA-256 on Linux (1.00x to 1.03x in
  run 2). The deleted first-party SHA-256 cannot be re-measured.
- System libcrypto behind the host port: **eligible pending Q3.** The gate
  passes, and inputs of 1 MiB or more hash 1.74x to 2.21x faster than core on
  a target without SHA extensions (rule: at least 0.9x). The site half
  already passes with the core backend: the port moves the 10k body hashing
  off the window thread, and `observe_cold_supplied` is 32 ms below
  `observe_cold` at 10k in run 2. With libcrypto the off-thread digest itself
  would shrink by about the W2 ratio (1.56x to 1.75x); that is not measured
  here, because the port's Linux backend is added only after a Q3 Accept
  ([[BPR-1449]] AC3).
- `QCryptographicHash`: SHA-256 0.66x to 0.82x core; rejected, as before.

## Linux host port adoption (2026-12-12)

The owner answered **Accept** to “Use the system libcrypto for feedback on
Linux?” in attended session `87e0648c1b41789c1978a68a231a702e`,
candidate `linux-hashing` at `9c9cf4146`. The decision
`995f3c0c-c673-4813-8eb9-5422c1c45ad9` was saved at 16:24 PST and recorded
through handback event 16.

The Linux GitHub adapter now uses EVP SHA-256 for the feedback body digest
port on the provider worker. If any native call fails, the port recomputes the
batch through the core SHA-256 port before returning. The central dependency
audit records `OpenSSL|CMAKE_MODULE|OpenSSL::Crypto` for the Linux product
graph. Linux packages declare system OpenSSL through the existing DEB
`libssl3t64` and RPM `openssl-libs` requirements.

**Native adoption check.** Ubuntu 26.04 x86_64 (WSL2 6.18.33.2,
i9-10900KF without SHA-NI), GCC 15.2, Qt 6.12.1, Release, system OpenSSL
3.5.5 (`libssl3t64` `3.5.5-1ubuntu3.8`). All tracked source hashes matched
`19d076f3dbe4c7100e68920c9b28bdeee0bbd3ab`.

- The desktop ELF directly needs `libcrypto.so.3` and imports `EVP_Digest`
  and `EVP_sha256`. It resolved the library to the file owned by Ubuntu's
  `libssl3t64` package. ELF SHA-256
  `633416d353e950638b43e7eebd311e0bc0b19e081d9cb34f97c51221942e707a`.
  The core-only configure omitted the dependency, the `core_sha256` ELF
  lacked it, and a configure pointed at `libcrypto.a` failed.
- `ctest --preset qualification-release` passed `core_sha256`,
  `application_review_queue_enrollment`, `application_feedback_counter_costs`,
  `application_body_digest_port` and `application_overview_feedback_public_path`.
  The body digest course compared known answers, boundaries, seeded bytes and
  composed feedback counts. The Overview course opened a recorded PR and
  checked the label counts and drill-down. Its trace observed 75 EVP digest
  calls, all on worker threads. The course also passed with jitter seed
  `1449`, two contention workers, threefold wait ceilings and 125% font
  width. A separate body digest run corrupted the first native output and
  refused the second call. All known answers still matched after the port
  retried the batch with core.
- The original native build stopped at GCC's `-Werror=range-loop-construct`
  in `review_queue_enrollment.cpp`. That loop now binds its pair by reference
  (`f1c3d2634`). The strict Release build and queue enrollment course passed
  after the fix. The macOS body digest course selected CommonCrypto and passed.

The feedback cost course reported these medians of five in milliseconds on
this station. The supplied 10k row used 20,015 digests and hashed zero bytes
on the window thread.

| Phase | 1k | 10k |
|---|---:|---:|
| Digest batch, core port | 3.671 | 40.136 |
| Digest batch, libcrypto port | 2.660 | 29.522 |
| Cold observation, no supplied digests | 7.534 | 81.518 |
| Cold observation, supplied digests | 3.544 | 44.742 |

## Windows x64 (BPR-1448, 2026-12-08)

[[BPR-1448]] ran the same driver natively on the Windows station, with a CNG
arm added to the harness (`BCryptCreateHash` on `BCRYPT_SHA1_ALG_HANDLE` and
`BCRYPT_SHA256_ALG_HANDLE`, one hash object per message, linked only by
`bench_hash_evaluation`), a `cpu` command that reads the SHA-extension and SIMD
flags from CPUID, and a `--configuration` option for a multi-configuration
tree (`4cab70bd3`). The station and build are in
[Stations and builds](#stations-and-builds). The tree was `windows-dev`
configured with `-DBPR_HASH_EVALUATION=ON` and built as
`windows-qualification-release` (Release, tests on).

By then core had adopted both candidates and the native backend: on Windows
`core` SHA-1 is sha1collisiondetection ([[BPR-1450]]) and `core` SHA-256 is
CNG, with HACL* as its fallback ([[BPR-1617]]). The first-party SHA-1 and
SHA-256 the original rules compare against are deleted, so the Windows rows
confirm the adopted code and decide nothing new for sha1dc or HACL*.

**Correctness** ([raw](RFC-BPR-0080/windows-x64-correctness.json) at
`0d6938d27`, [SHA-256 sweep](RFC-BPR-0080/windows-x64-sweep256.json) at
`1c707b0cd`; zero mismatches in every row). SHA-1 arms: core, first-party
block, sha1dc, CNG, Qt. SHA-256 arms: core, HACL*, CNG, Qt.

| Row | Cases per arm | Mismatches |
|---|---|---|
| Known answers (CAVP short, long, Monte, FIPS examples) | 233 per algorithm | 0 |
| Chunking | 335 per algorithm, plus 133 core against CNG | 0 |
| Seeded differential (seed 20261013, up to 256 MiB) | 4,608 per algorithm, plus 2,304 core against CNG | 0 |
| Git blob identities, trees and commits (`hash-object`, `write-tree`, `mktree`, `commit-tree`; Git for Windows 2.55.0) | 55 files (308.6 MB) and 78 objects per format | 0; `mktree` equals `write-tree` in both formats |
| This repository, SHA-1 (every object of the station's clone) | 189,989 objects, 5.53 GB (66,432 blobs, 108,158 trees, 15,371 commits, 28 tags) | 0; sha1dc detections 0 |
| This repository, SHA-256 (history converted by `fast-export`/`fast-import`) | 187,539 objects, 5.58 GB (66,307 blobs, 106,456 trees, 14,776 commits) | 0 |

The SHA-256 sweep needed two driver fixes on Windows. The station's checkout
is detached and had no `main` for `fast-export` to read, so it ran with a
temporary `main` at `4cb059386`, removed afterwards. Then Git for Windows
refused to import the history at a path with a `*` in its name, and the driver
hung holding the exporter's pipe; `1c707b0cd` imports into the bare converted
repository with `core.protectNTFS` off and closes its pipe ends.

`ctest -C Release -R '^hash_evaluation_'`: known answers, chunking and
collisions pass. The collision inputs give the macOS and Linux results:
SHAttered and SHA-mbles collide under plain SHA-1, sha1dc detects all four
files and the core refuses them; as Git blobs neither pair collides; the
reduced-round vector needs reduced-round detection.

**Throughput.** Two runs at `0d6938d27`
([run 1](RFC-BPR-0080/windows-x64-throughput-run1.json),
[run 2](RFC-BPR-0080/windows-x64-throughput-run2.json)), each the median of 7
after a warm-up, arms interleaved, in **wall-clock** time: the harness has no
per-thread CPU clock on Windows (`cpu_clock: wall`). They ran from an
Interactive Limited scheduled task with no other build on the station; the
spreads are mostly under 10%. CPUID: no SHA extensions (`sha_ni` false); AVX2,
AVX, SSSE3, BMI1 and BMI2 present. Ratios to core:

| Arm | Rule | Run 2, medians | Run 2, per-run | Run 1, medians | Run 1, per-run |
|---|---|---|---|---|---|
| sha1dc against core SHA-1 (the same library since BPR-1450) | — | 0.98x to 1.02x | 0.98x to 1.02x | 1.00x to 1.04x | 0.99x to 1.05x |
| First-party block SHA-1 (control) | — | 1.02x to 1.11x | 1.02x to 1.10x | 1.04x to 1.11x | 1.03x to 1.12x |
| HACL* against core SHA-256 (CNG on Windows) | — | 0.48x to 0.67x | 0.49x to 0.67x | 0.48x to 0.65x | 0.48x to 0.66x |
| CNG SHA-256 against core (the same backend) | — | 0.99x to 1.03x | 1.00x to 1.05x | 0.98x to 1.03x | 0.99x to 1.03x |
| CNG SHA-256 against HACL*, 1 MiB or more | at least 0.9x without SHA extensions | 2.01x to 2.07x | 2.03x to 2.09x | 2.01x to 2.08x | 2.02x to 2.06x |
| CNG SHA-256 against HACL*, W2 bodies | — | 1.55x | 1.55x | 1.60x | 1.57x |
| CNG SHA-1, all workloads | — | 1.41x to 1.74x | 1.41x to 1.74x | 1.41x to 1.76x | 1.41x to 1.75x |
| `QCryptographicHash` SHA-256 | — | 0.42x to 0.57x | 0.43x to 0.57x | 0.42x to 0.57x | 0.41x to 0.57x |

Run 2 in full, median MB/s over wall-clock time, ratio to core, and the run
spread:

| SHA-1 workload | core (sha1dc) | first-party block | sha1dc | CNG | QCryptographicHash |
|---|---|---|---|---|---|
| W1: 64 MiB, one update | 484 (1.00x; 7%) | 512 (1.06x; 8%) | 485 (1.00x; 2%) | 839 (1.73x; 4%) | 784 (1.62x; 12%) |
| W2: 20,015 bodies of 400 B | 401 (1.00x; 20%, 20.0 ms) | 444 (1.11x; 84%, 18.0 ms) | 408 (1.02x; 21%, 19.6 ms) | 566 (1.41x; 5%, 14.1 ms) | 639 (1.59x; 5%, 12.5 ms) |
| W3: 1 MiB | 483 (1.00x; 31%) | 493 (1.02x; 41%) | 479 (0.99x; 76%) | 838 (1.74x; 63%) | 783 (1.62x; 74%) |
| W3: 16 MiB | 482 (1.00x; 6%) | 504 (1.04x; 6%) | 474 (0.98x; 6%) | 825 (1.71x; 15%) | 764 (1.58x; 8%) |
| W3: 256 MiB | 475 (1.00x; 7%) | 503 (1.06x; 5%) | 479 (1.01x; 8%) | 823 (1.73x; 6%) | 771 (1.62x; 8%) |

| SHA-256 workload | core (CNG) | HACL* | CNG | QCryptographicHash |
|---|---|---|---|---|
| W1: 64 MiB, one update | 557 (1.00x; 10%) | 273 (0.49x; 6%) | 549 (0.99x; 5%) | 236 (0.42x; 8%) |
| W2: 20,015 bodies of 400 B | 364 (1.00x; 14%, 22.0 ms) | 242 (0.67x; 5%, 33.0 ms) | 376 (1.03x; 6%, 21.3 ms) | 206 (0.57x; 38%, 38.9 ms) |
| W3: 1 MiB | 566 (1.00x; 9%) | 272 (0.48x; 7%) | 558 (0.99x; 24%) | 239 (0.42x; 15%) |
| W3: 16 MiB | 552 (1.00x; 8%) | 269 (0.49x; 7%) | 558 (1.01x; 22%) | 237 (0.43x; 7%) |
| W3: 256 MiB | 543 (1.00x; 9%) | 268 (0.49x; 3%) | 547 (1.01x; 5%) | 234 (0.43x; 3%) |

**Window thread.** `application_feedback_counter_costs` in the same tree, the
port's core backend (CNG on Windows), medians in ms:

| Phase | Workload | Run 2 | Run 1 | Core hashed on the window thread |
|---|---|---|---|---|
| `observe_cold`, no digests | 1k | 9.21 | 9.15 | 2,015 bodies, 805 KB |
| `observe_cold_supplied`, digests from the port | 1k | 6.73 | 6.67 | none |
| `observe_cold`, no digests | 10k | 93.5 | 91.4 | 20,015 bodies, 8.04 MB |
| `observe_cold_supplied` | 10k | 67.7 | 68.7 | none |
| `digest_bodies`, core backend, off the window thread | 10k | 42.3, 41.6 | 40.2, 40.4 | |

**Decisions on Windows.**

- sha1collisiondetection: gate passes, every collision input detected on raw
  streams, the sweep detected nothing; it is the core SHA-1. Under MSVC the
  first-party whole-block SHA-1 (the control arm) is 1.02x to 1.11x sha1dc,
  where on macOS and Linux sha1dc was the faster. The rule compared sha1dc
  with the deleted first-party core SHA-1, which on macOS ran 1.45x to 1.95x
  slower than the control arm; that SHA-1 cannot be measured here, so the
  1.0x rule is not re-decided on Windows. The adoption rests on detection,
  which the control arm lacks, and on the macOS rule result.
- HACL*: gate passes. On Windows it is only the fallback behind CNG; its
  0.9x rule was against the deleted first-party SHA-256 and is not
  re-decided.
- CNG behind core ([[BPR-1617]]; the RFC placed it behind the host port, the
  owner's r4 amendment moved it into core): **passes.** The gate passes, and
  inputs of 1 MiB or more hash 2.01x to 2.08x faster than the portable core
  path (HACL*) on a target without SHA extensions (rule: at least 0.9x). The
  site half passes: the port moves the 10k body hashing off the window
  thread, and `observe_cold_supplied` is 23 to 26 ms below `observe_cold` at
  10k (rule: 10 ms).
- `QCryptographicHash`: SHA-256 0.42x to 0.57x core; rejected, as before.

## Raw results

Each file is the driver's complete output: the machine, the build, every line
the harness printed and the driver's own comparisons with Git. No path or
content from outside the repository and its seeded inputs is recorded.

| File | Revision | Phases |
|---|---|---|
| [macos-arm64-correctness.json](RFC-BPR-0080/macos-arm64-correctness.json) | `d9bfa436b` | known answers, chunking, collisions, differential, Git, both repository sweeps |
| [macos-arm64-throughput-run2.json](RFC-BPR-0080/macos-arm64-throughput-run2.json) | `3f9e45980` | W1 to W3, window-thread row |
| [macos-arm64-throughput-run1.json](RFC-BPR-0080/macos-arm64-throughput-run1.json) | `40870b777` | W1 to W3, window-thread row |
| [macos-arm64-first-tab-comparison.json](RFC-BPR-0080/macos-arm64-first-tab-comparison.json), [macos-arm64-large-review-responsiveness.json](RFC-BPR-0080/macos-arm64-large-review-responsiveness.json) | `6b0c7fb15` | the two end-to-end window-thread rows |
| [macos-x86_64-rosetta-correctness.json](RFC-BPR-0080/macos-x86_64-rosetta-correctness.json) | `d9bfa436b` harness | known answers, chunking, collisions, differential, Git |
| [linux-x64-correctness.json](RFC-BPR-0080/linux-x64-correctness.json) | `0ab3df682` | known answers, chunking, collisions, differential, Git, both repository sweeps |
| [linux-x64-throughput-run1.json](RFC-BPR-0080/linux-x64-throughput-run1.json), [linux-x64-throughput-run2.json](RFC-BPR-0080/linux-x64-throughput-run2.json) | `0ab3df682` | W1 to W3, window-thread row |
| [windows-x64-correctness.json](RFC-BPR-0080/windows-x64-correctness.json) | `0d6938d27` | known answers, chunking, collisions, differential, Git, the SHA-1 repository sweep (its SHA-256 sweep failed for want of `main`) |
| [windows-x64-sweep256.json](RFC-BPR-0080/windows-x64-sweep256.json) | `1c707b0cd` | the SHA-256 repository sweep (`main` at `4cb059386`) |
| [windows-x64-throughput-run1.json](RFC-BPR-0080/windows-x64-throughput-run1.json), [windows-x64-throughput-run2.json](RFC-BPR-0080/windows-x64-throughput-run2.json) | `0d6938d27` | W1 to W3, window-thread row |

`dirty` is true in the throughput and x86_64 files because documentation was being
edited in the working tree; the harness sources were the committed ones.

## Deterministic core platform SHA-256 — owner r4/r5, 2026-10-18

[[BPR-1617]] implements the [adopted architecture amendment](../rfcs/amendments/RFC-BPR-0080-platform-crypto-r4.md).
The owner directly selected CommonCrypto on macOS and CNG on Windows with
pinned HACL as the portable fallback; this selection supersedes the earlier
claim that OS CPU dispatch itself breaks determinism. All digest bytes,
SHA-1 collision detection, host scheduling and persisted identities retain
their contracts. Chrono duration/time-point arithmetic and caller-owned
explicitly seeded PRNG state are admitted; clock reads, implicit entropy and
global C RNG state remain prohibited. No generator or RE2 placement changes.

The public SHA-256 API remains noexcept. Copies duplicate the unfinished
prefix; moves transfer ownership. CommonCrypto uses an inline context and
HACL uses its existing block API. CNG uses the Windows 10+ SHA-256 pseudo-handle
and owns a hash handle per stream; construction/copy may allocate, while
updates allocate no first-party memory. Failed native initialization chooses
HACL before input. Failed native duplication/update/finalization terminates;
the API never returns a digest for a partially processed input. Backend
failure contracts use executable CNG stubs, explicitly separate from native
Windows observations.

### Direct observations

- macOS arm64, Apple M4 Pro, Darwin 25.6.0, AppleClang 21.0.0: the public
  `core_sha256` course passed known answers, block/padding edges, every split
  point, empty updates, independent copies, assignments and moves. LLDB stopped
  in `libcommonCrypto.dylib`'s `CC_SHA256_Update` with the stack
  `core::sha256 -> sha256_stream::update -> update_platform`; the traced child
  was then stopped by its own PID. This demonstrates actual native dispatch.
- Native JaegAW Windows 11 Home 10.0.26200 x64, Intel i9-10900KF, MSVC
  19.51.36260.0, SDK 10.0.26100.0: the exact public header, stream wrapper,
  CNG/portable sources and SHA-256 test file were transferred to one owned
  temporary directory. A standalone CMake Release build linked the pinned
  `dist/msvc-compatible` HACL source and system bcrypt, using `/W4 /WX
  /permissive-` for the course. Both native and portable courses passed,
  including independent copies, assignments and moves. `dumpbin /imports`
  showed bcrypt.dll and CreateHash, DuplicateHash, HashData, FinishHash and
  DestroyHash. Native/portable timing below also discriminates dispatch.
  Remote source SHA-256 values matched local bytes exactly; the committed
  [evidence manifest](_BPR-1617-platform-sha256.json) retains them. No Windows
  repository checkout or owner desktop was used. MSBuild's MSB8029 warning
  concerns its temporary output location; compilation and both courses passed.
- The new CNG contract runs the exact production source against an API stub:
  deep-copy independence and handle release, initialization-to-HACL fallback,
  and fatal refusal at duplication/update/finalization. It is not a substitute
  for the native Windows course above.
- The boundary contracts permit chrono arithmetic/time points and explicit
  seeded engines, reject clock reads (including aliases), random_device and
  global C RNGs, and reject unrelated crypto/clock capabilities even inside
  the two native SHA-256 source owners. The bcrypt link is Windows-branch-only.

### Compact bulk probe

Release probe through `core::sha256`, one update of 64 MiB, median of seven;
input byte `i` is `uint8_t(i * 131 + (i >> 7))`. Input preparation is outside
the timed interval; calls include stream creation/finalization. These are
loaded-machine observations, not the original full station evaluation.

| Platform | Native median / MB/s | HACL median / MB/s | Native/HACL |
|---|---|---|---|
| M4 Pro, AppleClang `-O3` | 21.352 ms / 3143.0 | 121.209 ms / 553.7 | 5.68x |
| i9-10900KF, MSVC Release `/O2` | 121.502 ms / 552.3 | 247.165 ms / 271.5 | 2.03x |

All four outputs equal
`fb8c3f34e6dc82d617c642e906c2d0ed1faf93041a7e4cc0e235b2cbd3fa4735`.
The probe compiles `sha256_hacl.cpp` plus exactly one native/portable source
and the same pinned HACL object; no alternate hash implementation enters it.

### Verification and remaining scope

The focused core-only pass covers the public SHA-256 course, Git object
identities and collision-vector refusals, the core body-digest port, CNG
contract branches and architecture boundaries. Formatting uses clang-format
22.1.8. Documentation verification and its 67 contract tests pass. The full
architecture contract initially passed 157/158; its one failure was the new
ownership fixture omitting its target source list. Adding that list made the
focused contract pass; no production-boundary relaxation was needed.
Final exact-candidate results are recorded in BPR-1617's checkpoint.

This amendment supplied focused native correctness evidence. The later
Windows station evaluation and Linux Q3 adoption are recorded above.
The [baseline reconciliation](#baseline-reconciliation) records BPR-1453's
regression and package evidence.

## Baseline reconciliation

[[BPR-1453]] compared the adoption paths at `a8b7f9ac8` to RFC_BASE_SHA
`5620a9f15a391dde7750112294f7562f2f64a32f`. The baseline's byte-at-a-time
SHA-1 and block-wise SHA-256 implementation files are gone. The replacement
hashes preserve digest values, persisted identity formats and key versions.
The body digest port adds transient observations. A restored snapshot can
still use the core hash when it has no supplied digest.

### Correctness and collision refusal

The adoption courses in [[BPR-1450]] at `23c6b345f` and [[BPR-1451]] at
`9a7235228` ran 47 and 144 focused rows respectively. The SHA-1 adoption
sweep checked 107,084 objects with zero mismatches and zero detections. The
SHA-256 adoption sweep checked the full SHA-256 conversion of main with zero
mismatches. The Windows and Linux station sweeps above also had zero
mismatches. Existing SQLite recovery and catalog rows, pinned digest cases
and Review Cycle retrieval/bundle rows retain the pre-adoption identity
values. [[BPR-1617]] checked the same public contract on CommonCrypto and
CNG, including independent unfinished prefixes and the CNG fallback and
failure branches.

The core stream refuses all four raw SHAttered and SHA-mbles vectors. The
plain control produces matching digests for each pair. At `a8b7f9ac8`,
`git_object_hasher::finish` is the common SHA-1 path for object construction,
the epoch host's `blob_matches` and the Git smart transport's
`blob_identity`. Each propagates refusal or excludes the unverified bytes.
The pack reader's lone `QCryptographicHash::Sha1` call checks the pack
trailer. The object and transport courses exercise ordinary valid packets.
[[BPR-1450]] records the same identity path through the Review Cycle
publisher before its owner-directed retirement in [[BPR-2308]]. The local
draft publisher retains `build_git_trees` and `git_commit_identity` and
refuses candidate construction when either reports collision detection.

### Native comparison with the original implementations

The later station harnesses compared some arms with the already-adopted
core. The [paired closeout samples](RFC-BPR-0080/closeout-native-baseline.json)
restore the immutable first-party arms in a disposable build. Each program
links the baseline and adopted sources side by side, verifies that every
timed workload produces identical digests, and interleaves seven samples
after a warm-up. The VS Release and GCC Release builds use the project's
hardening and pinned library provider code. Both run on the same i9-10900KF
station without SHA extensions. The throughput samples report wall time while native Windows and WSL2
run separately.

| Arm against original core | Windows x64 | Ubuntu 26.04 x64 | Result |
|---|---|---|---|
| sha1dc | 1.47x to 1.60x | 2.36x to 2.55x | The 1.0x SHA-1 rule passes on both stations. |
| HACL* SHA-256 | 0.84x to 0.86x | 1.05x to 1.10x | Linux passes the 0.9x portable rule. Windows falls below it on every workload. |
| CNG SHA-256 | 1.36x to 1.74x | — | The Windows default selected in r4 beats the original core in all five workloads. |

Windows uses pinned HACL only when explicitly selected or CNG cannot
initialize. The r4 owner instruction directly selects HACL as that portable
fallback. The earlier Q2 answer approves library eligibility and the
October macOS evaluation passed its 0.9x rule. The Windows fallback
measurement is a failure of the original W1–W3 threshold and remains
visible alongside the owner-selected backend decision. The standard Windows
path uses CNG. macOS uses CommonCrypto with the same HACL fallback. Linux
keeps HACL in core and uses the measured libcrypto backend for the
feedback worker after the owner's Q3 Accept.

### Window-thread work

The original macOS before/after feedback and first-tab runs remain above.
The 10k feedback observation uses 20,015 worker-supplied digests with zero
body bytes hashed on the window thread. Both original responsiveness
variants failed at keyboard reveal. [[BPR-1476]] traced the bug to Qt
viewport geometry at `b85b2f48d` and passed the Release responsiveness
course four times after the repair, including at `b97e3349a`. Keyboard
reveal took 12.7 to 15.5 ms, with no input or completion budget failures.
The historic Overview column variability is retained in the original table.
The body digests feed the kept tallies before that projection runs.

[[BPR-2308]] and [[BPR-2309]] retired Review Cycle capture and export in
November. Their original 16 MiB timing rows were omitted before retirement
and no longer describe a shipped command. The surviving local-draft syntax
callback still hashes the full document once per request to form its cache
key and queues classification on the syntax lane. The native samples
include a 16 MiB Git-blob framed key with the original and adopted SHA-1
streams. Windows medians were 54.27 ms and 34.54 ms. Linux medians were
84.51 ms and 34.05 ms. On the loaded M4 Pro the thread-CPU medians
were 66.25 ms and 25.91 ms. Each hash reads the same 16,777,216 source bytes
plus the 14-byte framing. Those are hash-only timings. The classifier
limits input to 8 MiB and returns `limit_exceeded` for 16 MiB. The composed
syntax course checks delivery of admitted input, and the syntax pane's
oversize course checks that no prefix is painted.

### Native release inventory

The vendored SHA-1 and portable SHA-256 libraries have pinned complete
archives, MIT notices and committed provenance under
[`third_party/sha1collisiondetection`](../../third_party/sha1collisiondetection/PROVENANCE.md)
and [`third_party/hacl-star`](../../third_party/hacl-star/PROVENANCE.md).
CommonCrypto ships with libSystem and CNG with Windows bcrypt. The
[release inventory](../development/release-packaging-maintainers.md#runtime-inventory)
records the platform split.

The Linux application has an ELF startup dependency on `libcrypto.so.3`
and imports `EVP_Digest` and `EVP_sha256`, verified at `19d076f3d`.
The Ubuntu file is owned by `libssl3t64` 3.5.5-1ubuntu3.8 from the
`openssl` source package. The system's copyright file names Apache-2.0.
The measured system library SHA-256 is
`d4e13113857c082b6b514a32e32e88eb160a4cfb654478f3fcb2078db8cc2622`.
The selected CMake dependency audit names `OpenSSL::Crypto`, the core-only
graph omits OpenSSL and the packaging graph declares `libssl3t64` (DEB)
and `openssl-libs` (RPM). The Linux deployer records OS-provided SONAMEs in
`runtime-closure.json`, which the installed file inventory hashes.
OpenSSL bytes and source are supplied by the distribution. The packaged
third-party source inventory covers the libraries distributed by
BetterPullReview.

The macOS audit used `513b2c0f5631b3a9939abac97495cb13bba4e33c`,
version 0.6.1, Qt 6.12.1 and AppleClang 21.0.0 on macOS 26.6.2.
The first local preparation reached an empty-cohort argv error in macOS
Bash 3.2. The producer revision fixes it and adds a local preparation
regression case. The numbered and unnumbered graph phase tests passed.

`tools/release.sh --version 0.6.1 --prepare-only --skip-tests` used the
tests-disabled universal graph and local ad-hoc seals. Its relocated
offscreen application and bundled CLI probes passed. The normal
`scripts/verify_release_package.py` returned `RELEASE_PACKAGE_OK` on the
expanded app, inspecting 54 installed files, 21 native images and 917
first-party compile units. `packaging/verify_release_sources.py` returned
`RELEASE_SOURCE_ASSET_OK` for the app ZIP, installed references, exact SPDX
and separate archive. Both Mach-O slices define `SHA1DCFinal` and
`Hacl_Hash_SHA2_sha256_update_nblocks` and import `CC_SHA256_Update`.
The installed notices and SPDX contain both MIT licences and the ZIP
contains their complete pinned source archives, among 22 verified source
archives. Each full MIT text matches the upstream archive, the tracked
notice and the installed notice. The original x86_64 correctness run above exercised Rosetta.
The current package audit inspects both slices on the arm64 station.

| Local artifact | SHA-256 |
|---|---|
| Desktop executable | `6217a6704e980b9d4f4c51c6e9841aa6db7e91dd618620f256baae9ddadef23e` |
| App ZIP | `553c8e1cf35e88d2839f00ffc0c6d2222331fd476fb02e4b31d68591754b15c1` |
| SPDX | `b44632bccd57e83d5f9c2253d3c62f1251e2fb69161bb7ceeb33e3b8c91675b8` |
| Corresponding-source ZIP | `f253968b20d665cec551dfff43132f260c91f280e4bab9960b81a644475a6a17` |

### Current integration checks

At `a8b7f9ac8`, the macOS `dev` desktop and focused targets built.
Overview feedback, ten selected body digest, SQLite, syntax and publication
rows, and the full Git cache and trimmed-pack update courses passed.
The exact 16 MiB syntax run used the existing Qt oversize fixture with
that input size. The classifier returned `limit_exceeded` with zero spans,
and the pane painted no prefix. The Debug first-tab comparison passed.
The first Debug responsiveness attempt observed exact source, keyboard
reveal and shutdown, then reported timing-budget misses. The automatic
retry reached CTest's 120-second limit. Debug timing is diagnostic under
the owner's rule. The earlier Release keyboard-fix evidence remains
recorded above.

The offline `core-only` build and all seven selected rows passed,
including SHA-256, Git objects, both architecture checks, the core
boundary and the dependency modernization contract. Package/runtime,
source-assets, security-audit and native-dependency audit contracts and
the composition source check passed 5/5. The focused phase-order contract
passed 7/7 after the Bash 3.2 correction. The documentation gate and its
88 tests passed.

The matched Release graph at `513b2c0f5` ran these three courses serially.
First-tab comparison reached `FirstTabExact`. The larger responsiveness
course rendered the exact initial and final source, revealed the keyboard
selection in 15.32 ms and shut down with no input or completion misses.
Its 24 Overview column changes performed zero provider reads, observations,
body parses or retallies, with one publication per change. Individual column
phase times of 12.86, 4.65 and 12.49 ms are retained. These phases use
previously kept tallies and do no body hashing.

| Feedback first observation | No supplied digest median (range) | Worker digest median (range) | Hashed bytes before / after | Supplied digests |
|---|---|---|---|---|
| 1k | 2.460 ms (2.309–2.700) | 1.905 ms (1.870–1.943) | 805,232 / 0 | 2,015 |
| 10k | 24.510 ms (23.680–24.727) | 20.306 ms (19.775–21.509) | 8,043,061 / 0 | 20,015 |

The two arms share the same current build and inputs. The 10k path qualifies
through the worker placement rule in addition to the improvement in the
original adoption trial. Historical and current timings use their recorded
Qt and product revisions.

## Small inputs, AWS-LC and real use (2026-12-25)

An investigation the owner asked for: can SHA-256 be faster without changing a
digest? It changed no product code and no adopted rule. "Today" below is core
before the [adoption that followed](#aws-lc-in-core-and-fewer-repeated-digests-2026-12-25).

### Speed by input size

`bench_hash_evaluation sizes RUNS SEED` (new) reports CPU time per digest for
18 sizes, arms interleaved, 15 runs after a warm-up. It covers one update and a
12-byte header followed by the rest. New arms: the one-shot product call, the
platform's one-shot call, and AWS-LC v5.19.0's generated assembly
(`99ba05918ab9a80159d7404f8aefc2c21fb668ed`, Apache-2.0 per file, each file
pinned by its own SHA-256, symbols renamed). Windows has no AWS-LC arm: its
files need NASM, which this build does not use.

Nanoseconds per digest, the least run of two sessions. The Macs and the station
were loaded, so medians are higher and vary more; both are in the
[raw results](RFC-BPR-0080/small-input-sizes.json).

| Machine | Arm | 32 B | 64 B | 400 B | 4 KiB | 1 MiB |
|---|---|---|---|---|---|---|
| M4 Pro | core one-shot, today (one session) | 72 | 103 | 200 | 1,612 | 392,458 |
| M4 Pro | core one-shot, leaner wrapper (prototype, one session) | 45 | 61 | 173 | 1,505 | 375,541 |
| M4 Pro | AWS-LC, ARM instructions | 34 | 43 | 151 | 1,480 | 375,417 |
| M4 Pro | `CC_SHA256` one-shot | 136 | 204 | 267 | 1,624 | 375,667 |
| M4 Pro | HACL* | 125 | 245 | 862 | 8,036 | 2,023,000 |
| i9-8950HK, macOS | core one-shot, today | 216 | 382 | 1,063 | 8,997 | 2,230,569 |
| i9-8950HK, macOS | AWS-LC, AVX | 147 | 290 | 914 | 8,467 | 2,118,953 |
| i9-10900KF, Linux | core one-shot, today (HACL*) | 254 | 485 | 1,641 | 14,623 | 3,740,100 |
| i9-10900KF, Linux | AWS-LC, AVX | 169 | 299 | 924 | 8,086 | 2,040,200 |
| i9-10900KF, Linux | libcrypto EVP | 375 | 494 | 1,055 | 7,410 | 1,826,000 |
| i9-10900KF, Windows | core one-shot, today (CNG) | 337 | 485 | 1,208 | 8,810 | 2,164,300 |
| i9-10900KF, Windows | HACL* | 284 | 550 | 1,913 | 16,948 | 4,424,700 |

- CommonCrypto itself is not slow on small inputs. Its `CC_SHA256` one-shot is:
  204 ns at 64 bytes, against 57 ns for the same library's
  `Init`/`Update`/`Final`. Core uses the second form and adds about 45 ns of its
  own: it prepares unused HACL* state and copies the context around each call.
- The macOS feedback port uses `CC_SHA256`, so it is now slower than core:
  9.2 ms against 7.9 ms for the 10k bodies (least of 5,
  `application_feedback_counter_costs`, Release).
- AWS-LC on the M4 equals CommonCrypto from 4 KiB up and saves about 10 to
  20 ns a digest below that, compared with the leaner wrapper.
- No available machine has SHA-NI, so no SHA-NI speed is claimed.

### Correctness

Zero mismatches in every completed row. Known answers (233 cases), chunking
(335) and the seeded differential (4,602, without the large inputs) passed for
AWS-LC AVX, SSSE3 and no-hardware code natively on both Intel CPUs. The SHA-NI
code passed known answers and chunking under QEMU 11.1.2 (`-cpu max`), as did
HACL*'s verified Vale assembly (`sha256-x86_64-linux.S`, a scratch arm that is
not in the harness). AWS-LC's published proofs cover SHA-384 and SHA-512, not
this SHA-256 code. The ARM hardware and no-hardware code passed the same three
rows natively on the M4 Pro.

### Real use

Every CommonCrypto SHA-256 call was recorded in the Release large-review
courses (515 files, 1,000 threads) on the M4 Pro. Hashing time is the call count
at the measured cost of its size.

| Course | Span | Window-thread digests | Repeats of an earlier digest | Window-thread hashing | Most in any 50 ms |
|---|---|---|---|---|---|
| `--first-tab` | 19.8 s | 104,341 | 100,711 | 7.4 ms | 0.9 ms |
| `--responsiveness` | 31.4 s | 95,499 | 91,845 | 6.8 ms | 1.0 ms |
| `--history` (log full after 78 s) | 78.1 s | 489,091 | 485,324 | 34.5 ms | 1.3 ms |

Workers hashed 0.5, 0.3 and 3.0 ms. Over 98% of window-thread inputs are 55
bytes or less. The responsiveness course and one of two first-tab runs passed;
the other missed one input-gap limit (188 ms against 100 ms) on the loaded,
traced machine. The history course was stopped at the time limit.

**On this review hashing is far too small a share for a user to notice, on any
backend.** The i9 takes up to about five times as long at these sizes, which is
still near 6 ms in any 50 ms. Large single inputs are rare: the largest seen was 30 KB.

Where the first-tab course's digests come from:

- `file_identity_of` from `decide_generated_files` and `project_generated`:
  67,980 of 104,341. They look each path up in the user's generated-file marks,
  even when there are none.
- `observe_read_state`: 20,000, or 4 per comment on each of 5 publishes. Each
  publish hashes every body and identity again.
- By inspection, `correlate_defects` hashes every thread's identity once for
  each saved defect. The fixture has none, so this was not traced.

**The largest case is modelled, not measured.** One read-state publish with
10,000 threads and 20,000 posts of 400 bytes makes 70,000 digests on the window
thread: about 8 ms on the M4, 41 ms on the i9 under Windows and 46 ms under
Linux. AWS-LC would make the Linux figure about 27 ms. Not repeating the work
would remove nearly all of it on every platform.

## AWS-LC in core and fewer repeated digests (2026-12-25)

Card: [[BPR-NNNN]]. The owner answered the investigation above:

> Yes AWS-LC is fine to take as a dependency

> We should also address the repeat hashing issue

The adopted rule is [amendment r6](../rfcs/amendments/RFC-BPR-0080-aws-lc-r6.md).
On macOS and Linux core now runs AWS-LC's SHA-256 blocks, chosen once for the
CPU, with HACL* as the fallback. On Windows it keeps CNG, and uses HACL* for a
whole input of 55 bytes or less. No digest changes.

### Core before and after

The same harness built twice, with core at `0b6744c6b` and with the adopted
core, run alternately: three sessions of 5 runs each, and three more of 9 runs
on Linux and the Intel Mac. Nanoseconds of CPU time for one one-shot digest, the
least of all sessions, before → after. The machines were in other use, so medians
are higher; both are in the
[raw results](RFC-BPR-0080/adopted-core-sizes.json), with the stream and all 18
sizes.

| Machine | Block function | 32 B | 64 B | 400 B | 4 KiB | 1 MiB |
|---|---|---|---|---|---|---|
| M4 Pro | ARM instructions | 66 → 20 | 92 → 35 | 185 → 140 | 1,452 → 1,392 | 353,375 → 353,292 |
| i9-8950HK, macOS | AVX | 222 → 148 | 383 → 274 | 1,063 → 895 | 8,850 → 8,491 | 2,231,703 → 2,071,919 |
| i9-10900KF, Linux | AVX | 233 → 138 | 447 → 256 | 1,495 → 830 | 13,450 → 7,498 | 3,426,100 → 1,868,000 |
| i9-10900KF, Windows | HACL* to 55 B, then CNG | 336 → 285 | 479 → 469 | 1,185 → 1,185 | 8,630 → 8,489 | 2,146,100 → 2,027,400 |

No size is slower on macOS or Linux, one-shot or streamed. On Windows some sizes
above 55 bytes differ by up to 3% either way; that path calls the same CNG
functions as before. The extra sessions were run because the first three showed
one size on each of those two machines at the same speed or slower, with the
unchanged HACL* rows slower beside them. The extra sessions did not repeat it.

### Correctness of the adopted core

`core_sha256_backend` checks known answers through every block function the CPU
can run, then compares each with HACL* over seeded random states, data and
alignments. It also compares core's one-shot and streamed digests with HACL*'s
for every length to 1,024 bytes and random ones to 64 KiB. `core_sha256` checks
the public API.

| Block function | Where both ran | Result |
|---|---|---|
| ARM instructions | M4 Pro | pass |
| SSSE3 | M4 Pro under Rosetta; i9-10900KF, Linux | pass |
| AVX, GCC and Clang | i9-10900KF, Linux | pass |
| x86 SHA instructions | QEMU `-cpu max` only | pass, no timing |
| HACL* (portable build) | M4 Pro; i9-10900KF, Linux | pass |
| CNG, with HACL* for one block | i9-10900KF, Windows, MSVC | pass |

These were built from the adopted sources with a script, not by CMake, except
where the checks below say so. No machine here has x86 SHA instructions.

### Repeated digests removed

Every SHA-256 call was recorded in the Release large-review courses (515 files,
1,000 threads) on the M4 Pro, with CommonCrypto still in core so the same recorder
saw both builds.

| Course | Window-thread digests before | After | Most window-thread hashing in any 50 ms |
|---|---|---|---|
| `--first-tab` | 104,341 | 15,457 | 0.9 → 0.3 ms |
| `--responsiveness` | 95,499 | 13,601 | 1.0 → 0.3 ms |
| `--history` | over 489,091 (log full after 78 s) | 165,541 (whole course, 221 s) | 1.3 → 0.3 ms |

All three courses passed. Most of what remains is taken once for each newly read
snapshot: the history course reads the same review again many times, and each
read derives its conversations' identities afresh.

What changed:

- `file_identity_of` for generated-file marks: the path is hashed only when the
  user has marks.
- `observe_read_state`: each accepted conversation's identities are derived once
  for each accepted snapshot and shared with the bulk reads and the defect join.
  Body digests come from those the worker already took with the snapshot
  ([[BPR-1447]]). A refresh replaces the bodies and their digests together, and
  drops the derived identities.
- `correlate_defects` hashed every thread's identity for every saved defect; it
  now looks each defect up in the same derived identities.
- Conversation lists: a path's identity is kept while the list is indexed again.
- The overview keeps its file paths' identities between publishes. [[BPR-1404]]
  meant to, but each publish cleared them first.
- The excerpt lookup of the comment cards, which every layout asks about every
  thread's file, keeps each path's identity.
- `file_identity_of` no longer allocates or builds its input byte by byte for a
  path of up to 256 bytes.

### Checks

On the adopted tree, macOS, Release, except where a row says otherwise.

| Check | Result |
|---|---|
| `core_sha256`, `core_sha256_backend`, the five CNG stub rows, `application_body_digest_port` | pass |
| `hash_evaluation_{collisions,chunking,known_answers}` | pass |
| Seeded differential, seed 20261225, 4,602 cases: core, HACL*, both AWS-LC arms, CommonCrypto, Qt | no mismatch |
| Core, application, conversation, defect and composition tests the change touches | pass |
| `application_composition_contract` | pass. It builds a second whole release application, so its first runs here, on a busy machine, needed longer than its 26-minute limit. The last run, over that build, passed inside it |
| `architecture_boundary_tests.py` (190), `core_boundary_tests.py`, both source gates | pass |
| `dependency_modernization_tests.py` (32, 1 skipped), `package_runtime_tests.py` (38, 2 skipped), `binary_dependency_audit_contract` | pass |
| clang-format 22 and clang-tidy 22 on every changed C++ file | pass |
| Documentation gate and its tests | pass, with a stand-in for the card ID that `main` still has to allocate |
| Linux, GCC, core-only CMake build | builds. Its SHA-256, CNG stub, diff and generated-file tests pass when started directly; CTest reported them as not run there, cause not found |
| Windows, MSVC | core's SHA-256 sources and tests, built by a script. The CMake build was not run |
| Debug build | not run |

`core_sha256_backend` and the seeded differential are the comparison with HACL*.
A digest of the window's sources that a composition contract pins was reset after
a review, which the card records.

### Decisions

| Question | Taken | Alternative |
|---|---|---|
| How to fetch AWS-LC | The nine files used, each pinned by SHA-256, at the release commit | The release archive, 160 MB |
| Linux feedback bodies | Still the system libcrypto on the worker (Q3) | Core. AWS-LC is faster to about 1 KiB on the i9, libcrypto beyond |
| macOS feedback bodies | Core. The CommonCrypto port was slower than core | Keep it |
| Windows | CNG, no AWS-LC | AWS-LC's Windows files, which need NASM as a build tool |
| ARM Linux | HACL*, unless the compiler targets SHA instructions | A run-time check. No ARM Linux build ships |
