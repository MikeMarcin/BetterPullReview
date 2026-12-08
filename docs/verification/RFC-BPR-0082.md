# RFC-BPR-0082 diff-engine evaluation report

[RFC-BPR-0082](../rfcs/RFC-BPR-0082-diff-engine-evaluation.md), mandates
`diff-engine-evaluation-r1` and `-r2` (the owner's Q1 and Q2 answers of
2026-10-13, and the L re-measurement Q1 asked for). Immutable RFC base
`cc9e9376e1fc02e2cdf3154fa56dfcc14991a8d5`. Station measured: **macOS only**
(Apple M4 Pro, 14 cores, 48 GiB, macOS 26.6.2, Apple clang 21, Release build).
Linux ([[BPR-1468]]) and Windows ([[BPR-1469]]) qualified the adopted stack
instead of measuring candidates, under the owner's 2026-10-13 delegation (see
[Platform status](#platform-status)); every gate below that says "on every
platform" was satisfied or failed on macOS alone.

Raw results: [macOS raw results](RFC-BPR-0082/macOS-raw.json) (every sample
time and every outcome), the [generated macOS tables](RFC-BPR-0082/macOS-results.md)
and the [suite adjudication](RFC-BPR-0082/suite-adjudication.json). The linked
shape's re-measurement after Q1 has its own [raw results](RFC-BPR-0082/macOS-L-raw.json)
and [generated tables](RFC-BPR-0082/macOS-L-results.md), with the baseline
measured again in the same run. The GitHub
oracle is [`diff-oracle-v1`](../../tests/fixtures/github/diff-oracle-v1/README.md).
The harness is described in its
[README](../../tests/evaluation/diff_engine/README.md).

## Recorded outcome per component

The thresholds are the RFC's, fixed before measurement. Each decision follows
mechanically from "Decision rules"; the gate and rule results behind it are in
the generated tables. No owner question is answered here. "Eligible pending"
means the candidate passed every gate and rule this station can decide, and
adoption waits on the named owner answer; it is not adopted.

| Component | Outcome | Deciding evidence |
|---|---|---|
| Primary line matcher | **Adopt linked xdiff, Myers with the indent heuristic** (`l-myers-indent`, [[BPR-1485]]), under the owner's 2026-10-13 waivers of the speed, size and approximation clauses for shape L (below). Every other candidate rejected. | Under the rule as adopted: P fails the correctness gate (2 refusals each, see below) and the primary rule. L, re-measured after Q1 as its own shared library with the whitespace mapping corrected, has no refusal and no invalid result, but fails the primary rule with every algorithm: 1.60–2.03× the baseline's median time on L inputs and 0.69–1.04× on pathological ones (memory 1.13–1.25× and 0.61–0.73×), so neither 2× faster nor 2× smaller, a regression above 10% on L, and 7 of the baseline's 11 approximate L and pathological comparisons still approximate. C O(NP) (dtl) fails correctness (crash, 6 invalid results refused, a resumed run that never ends); the first-party histogram fails the rule (slower on L, GitHub agreement below the baseline's). |
| Hunk sliding | **Adopted with the primary matcher**: Git's indent heuristic inside xdiff ([[BPR-1485]]). The core post-pass is rejected. | Git's indent heuristic raises GitHub agreement (P 65→77, L 66→78 of 78) at no measurable cost, but it runs inside Git's or xdiff's own matcher, so adopting it means adopting that matcher, which fails the primary rule (and, for P, the correctness gate). The core post-pass raises agreement (45→51) but costs 5–9% of compute per class, above the 5% limit. |
| Line-pair similarity | **Adopted: rapidfuzz-cpp** ([[BPR-1480]], done), after the owner's Q2 Accept of 2026-10-13. The engine now scores pairs with its Indel distance; outputs byte-identical over 1,162 cases, pairing phase 15.80 → 0.97 ms on the 10K-line, 300-edit benchmark. | rapidfuzz-cpp 3.3.4 Indel: pairing decisions bit-identical to the baseline's on all 86 comparisons; pairing phase 0.10× the baseline's on M and L; every gate passes on macOS. |
| Intraline ranges | **Adopt O(NP) over scalars (dtl)** ([[BPR-1481]]): the owner accepted its render set on 2026-10-13 (AC06); Q2 approved dtl for this per-line use. diff-match-patch: rejected. | dtl: every span valid, p95 per pair 0.0227 ms against 0.0250 ms, every gate passes on macOS. diff-match-patch with semantic cleanup: p95 per pair 0.0315 ms, worse than the baseline. |
| Review Cycle suggestion hunks | **No change.** | No primary matcher is adopted, so nothing replaces the bounded Myers. |

**Owner answer on L's speed, 2026-10-13** (mandate `-r3`): "I don't care about
that, just use it anyways so we don't have to maintain ours." It waives the
primary rule's speed and size conditions for shape L only. Re-read under it,
L passes every gate on macOS (correctness, determinism, the 10 ms stop budget by
abandoning its worker, placement, and Q1's condition in the measured shared
library shape) and the rule's GitHub-agreement and comment-flip clauses (L
Myers with the heuristic: 78 of 78 against the baseline's 45; 3,142 flips
against 289,126, 0 against 288,422 after [[BPR-1482]]). Memory on L inputs is
1.13–1.25× the baseline's and on pathological ones 0.61–0.73×. One clause is
neither speed nor size and still fails: "no approximate result where the
baseline does" on L and pathological inputs. L's own matcher never
approximates, and L is never approximate where the baseline is not, but 7 of
the baseline's 11 approximate comparisons (`bench-10000-300`, `bench-40000-300`,
`bench-100000-30`, `bench-100000-300`, `patho-huge-replacement`,
`patho-long-lines`, `patho-moved-blocks`) stay approximate under every L
algorithm through the shared pairing and intraline budgets (an unpaired
replacement or an omitted intraline pass; `AlignmentApproximate` covers
both). Asked whether the waiver extends to that clause, the owner answered **Accept**
on 2026-10-13, with the 7 approximations as known and out of scope. L
therefore passes every gate and every clause it is held to on macOS, and
`l-myers-indent` is adopted as the primary matcher and hunk sliding through
[[BPR-1485]], which also deletes the first-party matcher and, per the
restart-only answer, BPR-1366's pause and resume.

A result of no change keeps the current engine. Restart-only cancellation is
**not** enough for any candidate: the primary candidates' worst observed times
on this corpus run from 214 ms (dtl) through 247–441 ms (L, re-measured) to
460 ms (the first-party histogram), against the 10 ms stop budget, so
BPR-1366's resumable machinery stays whatever is adopted. *The owner accepted
restart-only cancellation on 2026-10-13 once xdiff is adopted; the machinery is
then deleted and a stopped diff is recomputed from scratch (worst seen with L
Myers and the heuristic: 265 ms median, 278 ms at most, on the 100,000-line,
300-edit benchmark pair; 200 ms on its 30-edit twin, 80–116 ms at 40,000 lines,
63 ms or less on every real file).*

## What was evaluated

| Name | Component | Shape | Source and pin |
|---|---|---|---|
| `baseline` | all | — | the engine at RFC_BASE_SHA |
| `p-<git>-<alg>` | primary | P | Git 2.39.5 and 2.56.0 built from kernel.org archives (SHA-256 checked against kernel.org's list), and the installed Git 2.50.1 (Apple Git-155); `myers`, `minimal`, `patience`, `histogram`; `--no-indent-heuristic` |
| `p-<git>-<alg>-indent` | sliding | P | the same with `--indent-heuristic` |
| `l-<alg>[-indent]` | primary / sliding | L | xdiff from Git 2.56.0, compiled with a first-party shim into its own shared library (`libbpr_eval_xdiff`, Q1's condition) and called through `xdl_diff` |
| `c-onp` | primary | C | dtl 1.21 (O(NP), Wu–Manber–Myers) over the engine's line classes |
| `c-histogram` | primary | C | first-party histogram matcher written for the evaluation, falling back to dtl |
| `c-slide` | sliding | C | first-party post-pass written for the evaluation |
| `c-rapidfuzz` | pairing | C | rapidfuzz-cpp 3.3.4 `CachedIndel`, integer scores from the Indel distance |
| `c-dmp` | intraline | C | diff-match-patch-cpp-stl `ba3bbe3` (Apache-2.0 port of Google's), semantic cleanup |
| `c-onp-intraline` | intraline | C | dtl 1.21 over Unicode scalars |

The JGit-derived histogram of the RFC is measured as xdiff's
`xhistogram.c` inside L (that file is JGit's, under EDL-1.0); the C histogram
is first-party, not a port. Every archive is acquired by the verified-archive
pattern (SHA-256, size and licence digest, re-extracted under the build tree)
behind `BPR_DIFF_ENGINE_EVALUATION`, off by default.

## Method

**Seam** ([[BPR-1465]]). New core overloads take a supplied primary match list
(the "bounded observation") or components that supply primary matches, a
post-pass over them, pair scores or intraline scalar matches. The engine
assigns line classes, validates every supplied value and refuses a comparison
whose values break its rules, so a candidate never publishes an invalid
alignment. The existing entry points were shown byte-identical to
RFC_BASE_SHA over 1,162 comparisons.

**Hook.** In the evaluation build the core is compiled with
`BPR_DIFF_ENGINE_EVALUATION`, and every executable links a hook that hands the
ordinary entry points the selected candidate. The existing suites therefore run
unmodified against each candidate. The process shape inside the hook runs Git
from the core's primary step (`git diff --no-index` over temporary files); the
harness instead measures P as it would ship: blobs already in a retained
repository, `git diff <blob> <blob>`, launched, stopped, killed and reaped
through the Git adapter's `process_support` supervision, then
`compute_file_diff(input, observation)`.

**Corpus** (86 comparisons). 12 BPR-1366 benchmark pairs (200 to 100,000 lines,
30 and 300 edits per thousand; byte-identical to the C++ benchmark's), 56 real
pairs (BPR-0625's large-review-v1 comparison and generated table, the BPR-0719
replica, google/UIforETW#74's five files, and 48 files changed between Git
2.39.5 and 2.56.0), and 18 pathological comparisons (identical lines,
repetitive, phase-shifted, one huge replacement, 12,000-scalar lines, moved
blocks, whitespace-only, Unicode, CRLF and lone CR; the whitespace and CRLF
pairs also under `ignore_trailing`, `ignore_all` and normalized endings). The
real `ScreenBufferTests.cpp` is not committable, so the BPR-0719 replica stands
in for it.

**GitHub oracle** (78 comparisons). UIforETW#74's recorded patches and 73
pairs recorded on `MikeMarcin/BPR-Test` (pull requests 52–69; see the
fixture README). Directxmath-336 is not used: its recording has no base
contents. The other `contracts/v1/*/files.json` patches are written by the
fixture generators, not by GitHub, so they are not an oracle.

**Statistics**, fixed in `make_report.py` before the final pass: a pair's
time is the median of 9 samples (3 interleaved rounds × 3 repetitions, the
candidate order rotated per pair and round); a class's ratio is the median over
its comparisons of candidate time over baseline time; memory ratios the same
from the peak memory the comparison added (Git's included for P);
stop-to-return is taken over samples a stop actually interrupted, at 15–95% of
the uninterrupted time. The station was shared with other agents' builds: the
one-minute load average during the timing pass had a median of 4.6 and peaked
at 35 on 14 cores, so absolute times are upper bounds; the interleaving keeps
the ratios comparable.

**L re-measurement** (after Q1, revision `39df8537a`). xdiff is built as its own
shared library, `libbpr_eval_xdiff.dylib`, which every evaluation executable
loads (`otool -L` on all 410 executables of the evaluation tree; none defines
an `xdl_` symbol itself). The whitespace mapping is corrected: xdiff's own
whitespace flags count CR, LF, VT and FF as whitespace, so a CRLF line matched
its LF twin and the engine refused the matches. Under any option other than
exact comparison xdiff now gets each line normalized as the engine normalizes
it, with no whitespace flag. Exact comparison is unchanged: every L alignment
except the two formerly refused `patho-crlf` ones is byte-identical to the
first pass. The baseline and the eight L variants were measured again in one
run (`run_measurements.py --modes measure,stops,determinism,rss --candidates
...`), with their suites and inventories. The station was heavily loaded (load
median 35, range 30–39, on 14 cores); the decision does not rest near a
threshold (L needs a ratio of 0.5 or less and measured 1.60 or more).

**Suites.** The RFC's list ran through `ctest` in the evaluation build:
`core_diff_compute`, `core_diff_semantics`,
`core_diff_transition`, `core_review_comment_range`,
`core_review_cycle_comparison`, `core_review_cycle_suggestion`,
`core_diff_compute_benchmark`, `application_diff_host`, all 15
`application_large_review_*` courses, and the diff fuzz target's corpus through
an uninstrumented replay driver (the libFuzzer graph is a separate
configuration). `core_diff_compute` and `application_diff_host` stop at their
first failed expectation, so generated copies that count failures instead
(inventories) list every changed expectation; each is adjudicated in
[suite-adjudication.json](RFC-BPR-0082/suite-adjudication.json).

*Correction (L re-measurement).* The first pass did not run the suites for every
candidate, and the first generated tables did not say so: its suite run stopped
after `p-2.56.0-minimal-indent`, so the eight L variants, P's 2.56.0 `patience`
and `histogram` variants and all eight installed-Git variants showed 0 tests,
and the tables were generated without the inventories, so no adjudication was
applied. The tables are now regenerated with the inventories, and a candidate
whose suites never ran is shown as "not run". The L variants' suites ran with
the re-measurement (their table supersedes the first pass's 8 "not run" L
rows). P's 2.56.0 `patience` and `histogram` variants and all eight
installed-Git variants ran afterwards in the integrated evaluation build
(revision `2b306d6ef` plus the adjudication edits; the same-build baseline
failed only `core_diff_compute`'s Release-only expectation) and are folded into
the first-pass tables. Their new failures are the adjudicated budget-model and
hook-artefact expectations and, under station loads of 40–47 from other
builds, `application_large_review_*` timing courses the baseline passed; those
timing failures are left unadjudicated, because every P variant already fails
its correctness gate on the corpus (2 refusals) and so is rejected whatever
they show.

## Gates, with commands and counts (macOS)

| Gate | How it was decided | Result |
|---|---|---|
| Correctness | `run_suites.py` and `run_inventories.py` against each candidate; `measure` validates all 86 comparisons per candidate (`validate_computed_file_diff`) and compares the reason with the baseline's. | Every P candidate, and L in the first pass: 2 refusals (`patho-crlf` under `ignore_trailing` and `ignore_all`: Git counts the CR of a CRLF line as trailing whitespace, the engine keeps line endings exact, and its class check refuses the matches). L re-measured: zero invalid results and zero new refusals; all 23 suite tests ran for each variant and failed only what the baseline failed in the same build, apart from adjudicated expectations: the budget-model `core_diff_compute` expectations (equally valid, as for P), a stopped preparation in `application_diff_host` that did not pause on two variants under load (interruption-model: xdiff is one restart unit), and one `application_large_review_prepared_open` timing comparison for `l-minimal` at load 30–39 that passed on a re-run at load 6 (timing-under-load). P's changed expectations that the inventories cover are adjudicated; under the shared station's load some P runs also failed `application_large_review_*` timing courses the baseline passed, left unadjudicated because P already fails the gate on its refusals. dtl as primary: 6 refusals (its restart past 2,000,000 path points returns common elements that join unequal lines), a crash (`std::length_error`) in `application_diff_host`, and a resumed run that never ends. Every C candidate other than dtl: zero invalid results, zero new refusals, and only changed expectations adjudicated as equally valid, interruption-model, hook artefacts or timing under load (passed on a re-run). |
| Determinism | `determinism` runs every candidate twice per comparison; P's digests compared across Git 2.39.5, 2.50.1 and 2.56.0. | Repeatable on 86/86 for every candidate. P `myers` and `patience` identical across the three Gits; `minimal` differs on 14 comparisons between 2.39.5 and the two newer Gits; `histogram` differs on 1 between 2.56.0 and the two older. Cross-platform, for the adopted stack only: byte-identical equivalence-tool output on macOS, Linux and Windows ([Platform status](#platform-status)). |
| Interruption | `stops`, on the 28 L-size and pathological comparisons, 10 stops each. | Baseline p95 0.40 ms. C candidates 0.22–0.77 ms. L returns at once by abandoning its worker, whose abandoned work runs on (p95 102–163 ms; re-measured 83–165 ms, return p95 below 0.001 ms). P 8.1–12.0 ms: the Git adapter's supervision polls every 10 ms wait slice, so P's latency is bounded by that slice plus the kill and reap; 2.39.5/2.56.0 variants sit around the 10 ms line, the installed Git's above it. |
| Placement | Boundary checks in the proposed placement. | P and L live in an adapter; C candidates would sit in the core, where diff-match-patch would need an owner library approval and dtl and rapidfuzz-cpp have one since 2026-10-13 (Q2; dtl for per-line intraline use only), and the first-party matcher and post-pass need the owner's approval of hand-written diff code in the core (AGENTS.md). P keeps the engine as its fallback. The shipping configuration acquires and links nothing new (below). |
| Licence | Per shipped file, below. | Recorded; owner answers named per candidate. |

The package and boundary check: a fresh `dev` configuration with the option
off has `BPR_DIFF_ENGINE_EVALUATION:BOOL=OFF`, no `_bpr/diff-evaluation`
stage and no reference to an evaluation target or definition in
`build.ninja`; `packaging/`, `third_party/` and `cmake/` are unchanged by this
work; `core-only` (269 of 273 tests pass, the four others are worktree
environment and pre-format effects) and `core_dependency_boundary`,
`core_boundary_contract`, `architecture_boundaries`,
`architecture_boundary_contract` and `git_protocol_boundary` pass.

## Licence, linkage and obligations

| Candidate | Files that would ship and their licence | Linkage | Obligations | Platform and Git-version dependence | Owner answer needed |
|---|---|---|---|---|---|
| P | none: runs the user's Git (GPL-2.0, a separate program) | process | none for BPR's distribution while Git is not bundled | needs Git ≥ 2.39 on every platform, with the engine as fallback; results depend on the Git version (`minimal` and `histogram` above) and the per-file launch costs 15 ms (pinned Git) to 28 ms (Apple's `/usr/bin/git` shim) | Q3 |
| L | `xdiff/*.c,*.h` of Git 2.56.0: LGPL-2.1-or-later, except `xhistogram.c`, EDL-1.0 | its own shared library, linked dynamically by an adapter (Q1's condition; the re-measured shape) | the library's corresponding source and a way to replace it (dynamic linking provides that, as for Qt); LGPL and EDL notices | none beyond the compiler; no stop hook (a stop abandons a worker) | Q1 answered Accept 2026-10-13 for this shape only; static linking stays refused |
| C dtl | `dtl/*.hpp` 1.21: BSD-3-Clause ("so-called BSD licence") | header-only, core | notice | the defects above would need fixing in a modified copy before any line-scale use | Q2 answered Accept 2026-10-13, per-line intraline use only |
| C rapidfuzz | `rapidfuzz/**` 3.3.4: MIT | header-only, core | notice | none | Q2 answered Accept 2026-10-13 |
| C diff-match-patch | `diff_match_patch.h` `ba3bbe3`: Apache-2.0 | header-only, core | licence and NOTICE; a modified copy must mark its changes, and a core copy needs one: the port calls `clock()` in its bisection loop even with its deadline disabled | none | an owner library approval (not asked: rejected on measurement) |
| C first-party | evaluation code, BPR's licence | core | none | none | owner approval of a hand-written diff algorithm in the core |

## Findings outside the decision rules

- **GitHub's hunks are xdiff Myers with the indent heuristic, joined at one
  line.** Linked xdiff Myers with the indent heuristic agrees with GitHub on
  78 of 78 recorded files once hunks one unchanged line apart are joined, which
  is what GitHub's REST file list does (`--inter-hunk-context=1`); its raw
  `.diff` does not join them, and on all 58 files with both the join turns one
  into the other exactly. BPR's comment-range emulation
  (`github_review_hunks`) joined only touching hunks, so it disagreed with
  GitHub wherever two hunks are one line apart, whatever the matcher: the
  baseline's BPR hunks matched GitHub on 32 of 78 files, xdiff Myers with the
  heuristic on 46. [[BPR-1482]] fixed the join without touching the matcher;
  see "Comment hunks after BPR-1482" below.
- **The Git command line is not GitHub.** `git diff` with Myers and the
  heuristic agrees on 77 of 78: on the BPR-0719 replica it slides the insertion
  differently, consistent with the command line trimming the common tail before
  xdiff, which `xdl_diff` and GitHub do not.
- **dtl 1.21 is unsafe as shipped**: invalid edit scripts past 2,000,000 path
  points, an uncaught `std::length_error`, and a plain `new[]` that a stop
  unwinding through it leaks.
- **GitHub's pull-request diff budget.** One pull request with all 73 files
  stopped producing patches after about 160,000 changed lines (`+0 -0`, no
  patch); large single files lose their file-list patch but keep a raw diff.
- **Pre-existing failures in this optimized build**, with the baseline:
  `core_diff_compute` fails "[[BPR-1366]] every phase of the large pair does
  work" in Release, also at RFC_BASE_SHA, and passes in the Debug `core-only`
  build; `application_large_review_responsiveness` and `_launch` fail "Down
  from a line out of view did not reveal the next", and `_cache_bytes` its
  footprint budget. They are the same for every candidate and are not
  attributed to any.
- **An exact primary costs pairing budget.** Exact matchers leave more and
  larger replacements for pairing, which spends the shared matrix budget: P and
  L lose intraline emphasis on 11,134 pairs against the baseline's 5,399 and
  stay approximate on 7 of the baseline's 11 approximate L and pathological
  comparisons. The intraline candidates do not charge that budget and lose
  emphasis on 858.

## Comment hunks after BPR-1482

[[BPR-1482]] makes `github_review_hunks` join hunks at most one unchanged line
apart, as GitHub's file list does. Every candidate was measured once more over
the corpus on the integrated build (revision `2b306d6ef`, `run_measurements.py
--modes measure --rounds 1 --reps 1`; results directory
`diff-evaluation-results/macos-bpr1482-refresh`). No alignment changed (every
segments digest equals the earlier runs'), and on every recorded file where a
candidate's hunks, joined as GitHub joins them, equal GitHub's, BPR's comment
hunks now equal GitHub's too: "BPR hunks exact" equals "GitHub exact" for all
39 candidates. The comment flips fall accordingly; the decisions above, which
compare each candidate's flips with the baseline's in the same build, do not
change.

| Candidate | BPR hunks exact (of 78), before → after | Comment flips, before → after |
|---|---|---|
| baseline (and `c-rapidfuzz`, `c-dmp`, `c-onp-intraline`) | 32 → 45 | 289,126 → 288,422 |
| `p-*-myers` (any Git) | 42 → 65 | 4,156 → 1,050 |
| `p-*-myers-indent` (any Git) | 45 → 77 | 3,680 → 538 |
| `p-*-minimal` / `-indent` | 40 → 62 / 43 → 70 | 7,658 → 4,538 / 7,174 → 4,020 |
| `p-*-patience` / `-indent` | 40 → 59 / 43 → 62 | 8,380 → 5,252 / 7,900 → 4,738 |
| `p-*-histogram` / `-indent` | 40 → 57 / 43 → 61 | 18,612 → 15,980 / 18,136 → 15,470 |
| `l-myers` | 43 → 66 | 3,622 → 516 |
| `l-myers-indent` | 46 → 78 | 3,142 → 0 |
| `l-minimal` / `-indent` | 41 → 63 / 44 → 71 | 7,124 → 4,004 / 6,636 → 3,482 |
| `l-patience` / `-indent` | 41 → 60 / 44 → 63 | 7,846 → 4,718 / 7,362 → 4,200 |
| `l-histogram` / `-indent` | 41 → 58 / 44 → 62 | 18,078 → 15,446 / 17,598 → 14,932 |
| `c-onp` | 37 → 49 | 4,204 → 3,794 |
| `c-histogram` | 31 → 40 | 18,900 → 16,322 |
| `c-slide` | 35 → 51 | 288,652 → 287,914 |

The generated tables keep the counts of the runs they come from; this table
supersedes their comment-flip and BPR-hunk columns.

## Intraline ranges after BPR-1481

[[BPR-1481]] adopts dtl for intraline ranges on top of [[BPR-1485]]'s xdiff
primary, after the owner's Q2 Accept and AC06 Accept (session
`3dcb3e5660345ff127118964cc309faa`, decision
`0552741d-9e4e-4c8b-8a7b-350e9d0326a8`, recorded in `a66d996df`). A similar
pair's ranges are the gaps between dtl's common scalars. Its comparisons are
counted by the step meter, not charged to the matrix budget, so
`MatrixCellsConsumed` now counts pairing alone; a pair whose
(left + 1) x (right + 1) grid reaches dtl's 2,000,000-point restart bound
keeps the budgeted table (no corpus pair does: the only long lines,
`patho-long-lines`, are never paired). The 86 corpus comparisons were computed
once through the product path (`product_file_diff`, a `core-only` Debug build)
and compared with `l-myers-indent` in `macos-bpr1482-refresh`, the same xdiff
alignment with the table's intraline pass:

| Measure (86 comparisons) | xdiff + table (`l-myers-indent`) | xdiff + dtl (BPR-1481) |
|---|---|---|
| Published and valid (`validate_computed_file_diff`) | 86 | 86 |
| Similar pairs | 18,645 | 18,645 |
| Pairs without intraline emphasis | 11,706 | 858 |
| Approximate comparisons | 9 | 8 |
| Matrix cells consumed | 176,974,001 | 159,739,202 |

Every span validates (UTF-8 boundaries, monotonic, inside the pair's
content). Emphasis comes back on six comparisons whose intraline passes the
budget used to stop: `bench-10000-300` (1,891 pairs), `bench-40000-300`
(2,480), `bench-100000-30` (1,702), `bench-100000-300` (2,238),
`git-po-bg-po` (998) and `git-po-sv-po` (1,539). Five of them stay
approximate, because pairing alone fills their 16 Mi-cell budget; only
`bench-100000-30` stops being approximate. The 858 pairs still without
emphasis are `patho-crlf`'s 286 under each of its three options: their lines
differ only in the line ending, which is not part of a line's content, so
there is nothing to emphasize. This is the same 858 the evaluation measured
for `c-onp-intraline` over the first-party primary. `core_diff_intraline`
tests the uncharged budget, the large pair's table and a stop inside dtl.

[[BPR-1485]]'s `tool_diff_xdiff_equivalence` over the same corpus now finds
the segments and pairs digests of all 86 comparisons equal to
`l-myers-indent`'s and GitHub agreement unchanged (78 of 78), and the
intraline digest different on 30: the six above, where emphasis returns, and
24 where dtl places equally short ranges differently from the table (the
evaluation found 25 such for `c-onp-intraline` against the baseline), plus
`bench-100000-30` no longer approximate. These are the differences of the
render set the owner accepted (AC06); that tool's comparison with the recorded
`l-myers-indent` intraline digests no longer applies once BPR-1481 lands.

## Open questions and the evidence for them

- **Q1 (linking LGPL xdiff), answered Accept on 2026-10-13** if xdiff is its
  own dynamically linked shared library, and only if every gate passes. L was
  re-measured in that shape with the whitespace mapping corrected: its two
  refusals are gone and it remains the most GitHub-faithful matcher measured
  (78/78 with Myers and the heuristic), but it fails the primary rule with every
  algorithm (1.60–2.03× the baseline's time on L inputs; 7 of the baseline's 11
  approximate L and pathological comparisons still approximate), so no L shape
  is adopted and the primary matcher stays the engine's.
- **Q2 (libraries in the core), answered Accept on 2026-10-13** for
  rapidfuzz-cpp and for dtl in per-line intraline comparison only. The owner
  was told dtl misbehaved as a whole-file line matcher. rapidfuzz-cpp gives
  identical pairing decisions with a pairing phase 10× faster (MIT,
  header-only) and is adopted through [[BPR-1480]]; dtl over scalars gives
  valid, slightly faster intraline spans (BSD-3-Clause, header-only); the
  owner accepted its render set (AC06), and it is adopted through [[BPR-1481]].
- **Q3 (results depending on the installed Git).** Blocks every P shape.
  Evidence: `myers` and `patience` were identical across 2.39.5, 2.50.1 and
  2.56.0 on all 86 comparisons, `minimal` changed on 14 and `histogram` on 1;
  the installed Apple Git adds 13 ms per launch over a plain build.
- **AC06.** The dtl intraline candidate's render set (10 corpus pairs whose
  emphasis differs from the baseline's, rendered by the product's diff
  workbench at revision `39df8537a`, byte-identical to the first pass's) is
  reviewed in its own new attended-review session
  (`3dcb3e5660345ff127118964cc309faa`, one Accept/Reject question). **The
  owner accepted it** on 2026-10-13 (decision `0552741d-9e4e-4c8b-8a7b-350e9d0326a8`,
  saved 2026-10-14T04:16:42Z UTC, actor human, no note), so dtl's per-line
  intraline adoption proceeds through [[BPR-1481]].

## Platform status

macOS: measured (this report). Under the owner's 2026-10-13 delegation, Linux
and Windows qualify the adopted stack instead of measuring candidates (the
baseline and the evaluation build are retired, so the process-shape hook's
Windows launch port is moot):

- **Linux x64** ([[BPR-1468]], 2026-12-07, `0ab3df682`): `libbpr_xdiff.so`
  linked dynamically, dtl and rapidfuzz-cpp header-only, the diff suites and
  both architecture checks 30 of 30, the six package and release audits, and
  the released 0.5.5 build 151 DEB carrying the library with its notice, offer
  and corresponding source.
- **Windows x64** ([[BPR-1469]], 2026-12-08, main `41a34fe0b`): the same
  shape with `bpr_xdiff.dll`, 30 of 30, the six audits, and the 0.5.5 build
  151 MSI carrying `bpr_xdiff.dll`, the notices and the offer, with the
  Windows corresponding-source ZIP.

Cross-platform determinism: the equivalence tool's raw output over the
regenerated 86-pair corpus is byte-identical on macOS arm64 (Debug), Linux x64
(Release, GCC) and Windows x64 (Release, MSVC)
([committed output](RFC-BPR-0082/xdiff-equivalence-0ab3df682.tsv), SHA-256
`9e524b8e…e94`), with GitHub hunk agreement 78 of 78 on each.

## Core placement amendment, 2026-10-18

[[BPR-1619]], mandate `core-boundaries-r1`, moves pure xdiff matching and C++
identifier refinement into core. The separately linked xdiff DSO, host worker
abandonment, syntax rules/version and existing native/evaluation obligations
remain unchanged. [Bounded verification](../issues/_checkpoints/BPR-1619/verification.md)
records current evidence; earlier candidate records retain their historical meaning.
