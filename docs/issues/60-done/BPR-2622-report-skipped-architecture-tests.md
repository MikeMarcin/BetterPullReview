---
schema: "implement-rfc.card.v1"
id: "BPR-2622"
title: "Report skipped architecture tests"
status: "Done"
rfcs: ["RFC-BPR-0135"]
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"T2"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"addb57971e6e615c74095e04c40f7acf90857f3b","evidence":{"kind":"command","detail":"macOS dev CTest passed architecture_boundary_entry_contract and skip_report_contract with the shared skip reporter."}}]
---

# Report skipped architecture tests

Review T2 at `75e0879dd`.

**Reproduced in CTest.** The directory-link test can call `skipTest` on a host unable to create the link. Its script calls plain `unittest.main()`. The repository checks every skip-capable script for the reporting runner and flags this file at line 298. This is a reporting failure. The architecture checks themselves passed here.

## Acceptance

- **AC01** The architecture tests use the shared skip reporter and the skip reporting contract passes.
