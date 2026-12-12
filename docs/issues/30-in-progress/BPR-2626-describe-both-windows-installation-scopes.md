---
schema: "implement-rfc.card.v1"
id: "BPR-2626"
title: "Describe both Windows installation scopes"
status: "In Progress"
rfcs: ["RFC-BPR-0038"]
depends_on: []
priority: "P3"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"T6"}
---

# Describe both Windows installation scopes

Review T6 at `75e0879dd`.

**Source comparison.** The README calls the MSI per-machine. The installer offers Just me and Everyone, and the package guide identifies Just me as the fresh-install default. Update the README so users know which installation needs machine access. Windows installation was not exercised.

## Acceptance

- **AC01** The README agrees with installer choices and the fresh-install default in the package guide.
