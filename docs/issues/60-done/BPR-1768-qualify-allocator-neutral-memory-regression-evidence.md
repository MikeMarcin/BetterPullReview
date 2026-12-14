---
schema: "implement-rfc.card.v1"
id: "BPR-1768"
title: "Qualify allocator-neutral process and allocated-heap regression evidence"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"origin_rfc":"RFC-BPR-0093","origin":"Owner-directed useful-test audit; remaining unqualified memory risk is a separate follow-up, not a current resource-qualification claim","reservation":"docs/issues/_reservations/BPR-1768--BPR-1768--1126a18b58a3.json","related_cards":["BPR-1763","BPR-1764","BPR-1371","BPR-1767"],"runtime":"build/mimalloc-memory-r8/","runtime_archive":"RFC-BPR-0093-closeout-ehdkjmnz main-runtime/ (Mac copy absent 2026-12-08)","milestone_plan":{"id":"bpr-1768-memory-evidence","path":"docs/rfcs/plans/bpr-1768-memory-evidence/milestone-plan.json"}}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"2f92214c4eaa3479db7cd4751d645ab705d1acd9","evidence":{"kind":"command","detail":"Inventoried the Windows and Ubuntu R8 archives and the missing Mac copy. Repeated the five closes in one application lifetime and retained the original resource contracts and limits in the ledger."}},{"criterion":"AC2","outcome":"pass","revision":"005cf6949d5fe9372b8447501001fc2e2901534b","evidence":{"kind":"command","detail":"The three native controls isolated resident and live-heap accounting. The live worker held and freed 64 MiB without corresponding mimalloc counter changes. See the platform and allocator records."}},{"criterion":"AC3","outcome":"pass","revision":"8b18176a8b0848fb60dbefaa415094f685fc86fa","evidence":{"kind":"command","detail":"All four native pairs distinguished the ordinary change from 256 MiB of retained allocations after owners were released. The ledger preserves all 180 samples and the original limits."}},{"criterion":"AC4","outcome":"pass","revision":"8b18176a8b0848fb60dbefaa415094f685fc86fa","evidence":{"kind":"observation","detail":"Approved in decision 8dcc2e5d-d5f4-4011-beef-d9fb17bc3ba4. The optional checker passed four native pairs and rejected 56 alterations with Python optimization enabled. Original failures remain separately reported."}}]
---

# Qualify allocator-neutral process and allocated-heap regression evidence

## Boundary and retained risk

The owner requires mimalloc and useful passing tests. The RFC-BPR-0093 audit
separates direct cache/ownership/source/latency contracts from absolute process
footprint envelopes calibrated from particular baseline-allocator measurements.
The historical limits and actual failures remain evidence. Reporting them as
telemetry is not a memory-use reduction, an accepted leak repair, a renewal of
the v0.3.3 waiver, or proof that arbitrary process memory growth is bounded.
This follow-up owns that remaining qualification risk; it is not a new final
RFC closeout dependency under the owner's bounded mandate.

Native zone/process-heap/mallinfo counters do not cover mimalloc. A pinned
mimalloc statistics probe also underreports a 64 MiB allocation held by another
live thread until that thread collects. Heap-block visiting assumes no
concurrent threads in that heap. None is an already-qualified all-thread live-
heap oracle. Sampled native process footprint/peak includes allocator retention,
OS accounting and toolkit state; it is not equivalent to live allocated bytes.

The first repeated full-composition prototype's calibration failed fairness:
Linux baseline grew less yet failed while mimalloc's larger initial variation
made its allowance larger. That rule was rejected. A subsequent real Home →
Close review → reopen → large-source experiment within one composition observes
last-three post-collection ranges of 6.12 MiB on Mac and 6.79 MiB on Linux with
mimalloc, exceeding its predeclared 4 MiB settled range. No new green trend rule
was invented. Deliberately retained comparison owners are a separate, directly
failing ownership control. Exact producer identities, raw partial/complete
reports, failed harness attempts and decisions are retained in the
[allocator ledger](../../verification/RFC-BPR-0093.md) and the runtime root.

## Investigation and acceptance

- AC1: Adopt the exact current source, native binaries/runtime, allocator,
  toolkit, fixture, process lifetime and workload. Reuse the existing raw
  evidence and distinguish a real long-lived product workflow from restarting
  composition in a process that production would exit. Preserve current
  cache/ownership/source/latency assertions and historical numerical limits.
- AC2: Establish what an observation covers: live owned objects, allocated
  bytes, committed/resident/reusable pages, current process footprint, or native
  peak. Validate any allocated-heap oracle with held/free and cross-thread
  counterexamples; do not infer coverage from zeros, statistics labels or
  quiescent application jobs while other threads remain live.
- AC3: Propose a memory regression signal justified across the selected native
  allocators/platforms, with a representative sustained workload and a failing
  deliberate retained-owner/cache or allocation-leak control independent of
  known owner counts. Preserve all raw current/peak samples, collection costs,
  cold/warm phases and actual false positives. A noise model must be justified
  before using it; do not tune a threshold or baseline until the course passes.
- AC4: Implement and verify a causal product improvement or an explicitly
  approved, useful test amendment, retaining the original failure record and
  practical limits. No purge-delay-zero default, production collection hook or
  process/child global policy is authorized by this card alone. Any proposed
  default needs representative responsiveness/public-path verification and
  affected native/package evidence. Keep the risk unqualified until then.

## Final useful-test boundary

Native final `e75a78a72` / main `e1d222aab` verifies all four resource contract
paths on Mac/Windows/Ubuntu, with actual retained-middle-owner failures and
original plain numerical failures retained separately. These are semantic/
cache/ownership/source/lifecycle checks. They do not substitute a process-
memory regression signal or qualify arbitrary live allocations/retained pages.
The unchanged limits and large MI footprint/peak observations remain in the
[final ledger](../../verification/RFC-BPR-0093.md#corrected-held-b-barrier-and-final-native-evidence).
No trend rule or product setting is adopted, and this card stays Backlog.
The corrected held-B preparation-tail barrier and later bounded Windows close
pair do not establish a memory-use reduction or explain every timing miss.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. No trend rule or memory regression signal adopted yet; unchanged since its 2026-10-26 triage.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Judged against main 2026-12-08

Verdict: **STILL-VALID, not started in this lane.** Since the 2026-10-26 triage
no commit adopts a memory regression signal, changes the four resource
contracts or touches the allocator; RFC-BPR-0093 stays Auto-Verified.

Two facts change how the next round starts:

- The raw evidence AC1 tells the next round to reuse is no longer on this Mac.
  `build/mimalloc-memory-r8/` left the main checkout in the RFC-BPR-0093
  archive cleanup, and the archive the
  [ledger](../../verification/RFC-BPR-0093.md#administrative-archive--accepted-pack-cleanup)
  names, `/Users/jaeger/.codex/rfc-archives/RFC-BPR-0093-closeout-ehdkjmnz/`,
  does not exist here any more (checked 2026-12-08; `~/.codex` holds no
  `rfc-archives`). The Windows (`C:/code/bpr-rfc-archives/…`) and Ubuntu
  (`/home/mmarcin/.local/state/bpr-rfc-archives/…`) copies were not checked
  from this lane. AC1 must first find which raw records survive; the ledger's
  summaries and numbers remain.
- The work needs native Windows and Ubuntu runs (AC3 across "the selected
  native allocators/platforms") and, for AC4, either a causal product change or
  an owner-approved test amendment. A single Mac lane can do neither alone, so
  the next round should be a station run with JaegAW and the Ubuntu host
  reachable, starting with AC1's evidence inventory and AC2's oracle
  counterexamples on all three.

## Native controls and repeat review, 2026-12-12

[Measurements and source identities](../../verification/BPR-1768.md) include
the surviving Ubuntu and Windows R8 archives, six optimized allocator
controls and three macOS application runs. The Mac archive is still missing.
The control at `005cf6949` distinguishes allocations, collection and frees
while a worker stays alive. On all three systems mimalloc's reported current
bytes missed the worker's entire 64 MiB batch and stayed high after it freed
the batch. The existing review ownership check caught its injected fault.
Both the good and bad runs fit the rejected 4 MiB settled range.

AC1 and AC2 now have native control evidence. AC3 still needs a useful
independent signal over the sustained workload on all three systems.
AC4 still needs a causal improvement or the owner's test amendment. The old
limits, their misses, and the product's allocator policy remain unchanged.

## Five-close evidence on 2026-12-13

[The proposed check and twelve runs](../../verification/BPR-1768.md#proposed-opt-in-check)
address AC3. On macOS Debug and Release, Windows Release and Ubuntu
Debug, all four injected runs crossed the predeclared limit and all
four ordinary changes stayed below it. All eight released the tracked
owners. The unchanged resource contracts passed on all four builds.
The separate cold and peak limits still have real misses. AC4 remains
open pending an explicit test decision or a causal product improvement.

The single decision `five-close-check` is ready against `8b18176a8` in
attended session `84c8e443c5197acc1f72fbebfdd45a1b`. Its external state is
`/Users/jaeger/.attended-review-state/bpr-memory-20261213.Qo8oWUDn/state`.
No verdict has been recorded. The decision concerns the opt-in check alone.

## Owner review on 2026-12-13

Session `84c8e443c5197acc1f72fbebfdd45a1b` returned through event 6.
The reviewed revision was `8b18176a8b0848fb60dbefaa415094f685fc86fa`.

- Accepted `five-close-check` (`8dcc2e5d-d5f4-4011-beef-d9fb17bc3ba4`).

The owner approved the optional diagnostic only. The [verification
record](../../verification/BPR-1768.md#running-the-approved-diagnostic)
gives the command and results. The checker distinguished all four pairs
and refused all 56 altered reports. The original cold and peak limits,
including the observed misses, remain in force. The experiment changes
neither the default tests nor the application's allocation policy.
