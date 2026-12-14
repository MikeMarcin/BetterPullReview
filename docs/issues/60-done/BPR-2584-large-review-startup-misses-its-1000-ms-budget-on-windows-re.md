---
schema: "implement-rfc.card.v1"
id: "BPR-2584"
title: "Large review startup misses its 1000 ms budget on Windows Release"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json","origin":"full Windows suites on 2026-12-08, recorded on BPR-2525","milestone_plan":{"id":"bpr-2526-windows-large-review-startup","path":"docs/rfcs/plans/bpr-2526-windows-large-review-startup/milestone-plan.json"}}
acceptance: [{"criterion":"Diagnosed with BPR-2526 and the startup render meets its Windows Release budget","outcome":"pass","revision":"8e22792438818d392dc5397ee62780d74164c717","evidence":{"kind":"artifact","detail":"JaegAW directLarge14, directLarge15, directLarge16 and directFull6. Checked JUnit, benchmark SHA-256 and launch, launch-course and responsiveness reports. Composition 781.33 to 836.36 ms, main to Home 797.12 to 853.05 ms and process to Home 819.77 to 852.47 ms under 1000 ms. Fresh-profile store creation isolated at ed0325893. Seven failures outside the three timing courses in directFull6."}}]
---

# BPR-2584: Large review startup misses its 1000 ms budget on Windows Release

## Finding

`application_large_review_launch` and `_responsiveness` measured `composition_startup_render` 1150.5 and 1022.6 ms (`main_to_home_render` 1165.8 and 1038.0 ms) against 1000 ms in a full Windows Release suite; it also failed in build 151. Related to the startup regression on BPR-2526.

## Acceptance

- Diagnosed together with BPR-2526's bisect; the startup render meets its budget on Windows Release, or the owner decides the budget.

## Direct Windows checks on 2026-12-13

The [Windows profile and paired measurements](../30-in-progress/BPR-2526-windows-release-large-review-timing-misses.md#direct-windows-checks-on-2026-12-13)
isolate startup work on fresh profiles. At `ed0325893`, two warm
process-to-Home runs dropped from 1,374.4 and 1,345.1 ms to 850.5 and
814.6 ms. The first launch still took 1,093.2 ms. With the shutdown fix
also linked, the first launch missed composition at 1,022.8 ms and the
first responsiveness run at 1,014.8 ms. The 1,000 ms limit remains in
force. Keep the full candidate checks with [[BPR-2526]].

### Registered Windows Release repeat on 2026-12-13

In the [second series](../30-in-progress/BPR-2526-windows-release-large-review-timing-misses.md#second-registered-windows-series-on-2026-12-13)
the two composition measurements in each of runs 4 and 6 were below
787 ms. Run 5 measured 5,140.4 and 6,551.0 ms. Its outer process reached
main at 22.1 ms and Home at 6,588.4 ms. The large outlier is after main.
It remains a missed 1,000 ms limit. The other two launches failed a
separate theme check.

### Windows Release suite at 8b9101d79

In `directFull1` on JaegAW the two composition renders took 811.0
and 772.0 ms. The two main-to-Home times were 826.5 and 787.9 ms and
the launch process reached Home in 811.1 ms. The 1,000 ms limit held
on this run. [The two later misses in Launch](../30-in-progress/BPR-2526-windows-release-large-review-timing-misses.md#windows-release-suite-at-8b9101d79)
remain failures. The startup outliers in the earlier repeated measures
still need checking on the next image.

### Windows Release startup at a3a203b98

In the [third series](../30-in-progress/BPR-2526-windows-release-large-review-timing-misses.md#third-registered-windows-series-on-2026-12-13)
all three launches met both the composition and main-to-Home limits.
The separate responsiveness executions took 1,866.8, 1,023.6 and
817.6 ms for composition, and 1,893.8, 1,056.9 and 834.5 ms from main.
Two of those three missed 1,000 ms. No budget change has been applied.

### Windows Release startup at e32a7c3a0

The [three repeats after the refresh change](../30-in-progress/BPR-2526-windows-release-large-review-timing-misses.md#registered-windows-release-checks-at-e32a7c3a0)
still missed startup in five of six executions. In run 11, when
neither execution reported any later limit miss, composition took
1,068.8 and 1,222.8 ms. The startup requirement remains open.

### Windows Release suite at e32a7c3a0

Both startup renders in `directFull2` passed. Responsiveness measured
835.67 ms for composition and 854.29 ms from main to Home. Launch
measured 917.19 and 941.94 ms, with process to Home at 971.66 ms.
Both tests failed later in the same runs, as recorded on [[BPR-2526]].
The earlier repeated startup misses remain open.

### Third direct Windows Release suite on 2026-12-13

On JaegAW at fb6e5676b both composition starts passed. The launch
child missed main to Home at 1,020.30 ms and process to Home at
1,070.25 ms. The separate responsiveness course passed at 819.65 ms
from main to Home. [[BPR-2526]] records the later phases.

### Fourth direct Windows Release suite on 2026-12-13

In `directFull4` at `99c61987a` on JaegAW, both composition starts
passed the 1,000 ms limit at 881.84 and 840.78 ms. Launch also met the
process-to-Home budget at 920.43 ms. The immediately preceding
standalone series missed the limit by several seconds. [[BPR-2526]]
retains both results for the repeatability check.

### Fifth direct Windows Release suite on 2026-12-13

In `directFull5` on JaegAW at `d42b2b745`, composition took 820.28 ms
in launch and 823.76 ms in responsiveness. Main to Home took 836.09
and 840.72 ms, and process to Home took 859.27 ms in launch. Each met
1,000 ms. The later theme phases failed as recorded in [[BPR-2526]].
These startup results do not erase the standalone failures.

### Sixth direct Windows Release suite on 2026-12-13

At `8e2279243` on JaegAW all four runs met the original 1,000 ms
limit. The paired figures are launch and responsiveness. The last
column includes process creation in launch. All values are in ms.

| Run | Composition 1 | Composition 2 | Main to Home 1 | Main to Home 2 | Process to Home |
|---|---|---|---|---|---|
| `directLarge14` | 802.51 | 836.36 | 819.01 | 853.05 | 842.18 |
| `directLarge15` | 781.33 | 829.61 | 797.12 | 848.90 | 819.77 |
| `directLarge16` | 810.46 | 814.29 | 826.29 | 831.31 | 848.98 |
| `directFull6` | 812.66 | 828.76 | 828.54 | 845.86 | 852.47 |

The fresh-profile fix at `ed0325893` avoids creating unused stores
during startup. The earlier misses stand. These results close the
startup criterion. [[BPR-2526]] tracks the additional full-suite rows
for launch and History and records the seven failures elsewhere.
