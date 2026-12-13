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
| Q3: may the Linux build link the system libcrypto directly? | Accept ([[BPR-1449]]) | 2026-12-12 |

## Decisions

The macOS rows retain the decisions at the time of the original evaluation.
The Windows and Linux rows include the later station decisions.

| Component | Role | Decision | Rule result on macOS arm64 |
|---|---|---|---|
| sha1collisiondetection | SHA-1 Git identities and verification of fetched bytes | **Eligible pending Q1** | Gate: zero mismatches. Detection: both public pairs detected while plain SHA-1 collides; the repository sweep detected nothing. W1 to W3: 2.55x to 2.96x the current core SHA-1 (rule: at least 1.0x; run 1: 2.06x to 3.03x), and 1.53x to 1.90x the control arm. The digest-using rows and the four refusal points belong to adoption. A Q1 Accept is necessary but not sufficient: the AC03 finding below also needs an amendment or a Git-framed collision vector (the owner accepted that amendment on 2026-10-13). |
| HACL* `Hacl_Hash_SHA2` | Core SHA-256 | **Eligible pending Q2** | Gate: zero mismatches, including `main`'s whole history as SHA-256. W1 to W3: 1.18x to 1.48x the core SHA-256 (rule: at least 0.9x; run 1: 1.32x to 1.71x). The block-level wrapper allocates nothing. |
| CommonCrypto behind a host port | Bulk SHA-256 the host already holds, on macOS | **Throughput condition passes; site decision pending [[BPR-1447]]** | Inputs of 1 MiB or more: 7.11x to 8.54x core (rule: at least 3x on a SHA-extension target; run 1: 7.35x to 9.56x). The site condition (10 ms less window-thread hashing at 10k, or none on the window thread) can be measured only with the port built. |
| CNG `BCrypt*` | The same, on Windows | **Passes; in core since [[BPR-1617]]** | Measured on the Windows x64 station (no SHA extensions; see [Windows x64](#windows-x64-bpr-1448-2026-12-08)): gate zero mismatches; inputs of 1 MiB or more 2.01x to 2.08x the portable core path, HACL* (rule: at least 0.9x on a target without them). The site moves the body hashing off the window thread: 23 to 26 ms less at 10k. |
| System libcrypto behind the port | Feedback body SHA-256 on Linux | **Adopted after Q3 Accept** | Measured on the Linux x64 station (no SHA extensions; see [Linux x64](#linux-x64-bpr-1449-2026-12-07)): gate zero mismatches; inputs of 1 MiB or more 1.74x to 2.21x core SHA-256 (rule: at least 0.9x on a target without them; run 2: 2.02x to 2.07x). The site already moves the body hashing off the window thread. |
| `QCryptographicHash` | Identity and bulk roles | **Rejected, as before** | SHA-256 at 0.52x to 0.71x core over both runs, as the RFC's grounding table found (247 against 433 MB/s). Its SHA-1 is 2.64x to 4.84x core, also as the grounding found, but detects nothing. Its existing non-identity uses are unchanged. |
| First-party SHA-1 hashing whole blocks | The RFC's control arm | **Measured, not adopted** | 1.45x to 1.95x core SHA-1 over both runs, below sha1dc on every workload. [[BPR-1452]] takes it up only on a Q1 Reject. |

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

**Finding for AC03.** A Git identity hashes `<type> <size>\0` before the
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

## What adoption still needs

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
RFC-BPR-0080 remains In Progress. BPR-1453 retains the full acceptance
reconciliation, including the original regression and package obligations.
