---
schema: "implement-rfc.card.v1"
id: "BPR-2626"
title: "Describe both Windows installation scopes"
status: "Done"
rfcs: ["RFC-BPR-0038"]
depends_on: []
priority: "P3"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"T6"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"dbea2ac763d9ff3646b693521dcb661afaf8f52a","evidence":{"kind":"command","detail":"Verified the two radio choices and initial user scope in packaging/windows/InstallRoot.xml against docs/development/release-packages.md and README.md. python3 scripts/verify_documentation.py --root . passed."}}]
---

# Describe both Windows installation scopes

Review T6 at `75e0879dd`.

**Source comparison.** The README calls the MSI per-machine. The installer offers Just me and Everyone, and the package guide identifies Just me as the fresh-install default. Update the README so users know which installation needs machine access. Windows installation was not exercised.

## Acceptance

- **AC01** The README agrees with installer choices and the fresh-install default in the package guide.
