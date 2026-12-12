---
schema: "implement-rfc.card.v1"
id: "BPR-2623"
title: "Apply Debug timing exclusions to every release profile"
status: "Done"
rfcs: ["RFC-BPR-0038"]
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"T3"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"46c7e76001f2581242657828d45e755620a923b7","evidence":{"kind":"command","detail":"macOS dev CTest passed test_suite_runner_contract and release_source_assets_contract. Storage, broad and comprehensive Debug selections account for all eight dedicated timings after focused inclusion. Release keeps all rows."}}]
---

# Apply Debug timing exclusions to every release profile

Review T3 at `75e0879dd`.

**Reproduced with the configured test inventory.** The release script applies its eight-test timing exclusion only for the comprehensive profile. With `--test-profile normal --test-scope storage`, the Debug selector chose 205 tests including all eight excluded by the comprehensive branch. The runner propagates failures and the release shell exits on a failure. I tested the selection, without running a release.

## Acceptance

- **AC01** The eight dedicated timing rows are omitted and accounted for after scope expansion. Debug functional and Release selections keep their coverage.
