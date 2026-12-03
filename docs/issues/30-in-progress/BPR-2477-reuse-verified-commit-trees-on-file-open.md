---
schema: "implement-rfc.card.v1"
id: "BPR-2477"
title: "Reuse verified commit trees when a PR file opens"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2477--BPR-2478--8aa23dcdd92d.json"}
---

# Reuse verified commit trees when a PR file opens

## Acceptance

- Check an exact commit, optional first parent and present root tree in one Git process, including the missing-root case.
- Use one retained-epoch inspection for both sides of a selected or prepared sparse comparison while preserving exact side, authority, residency and revocation checks.
- Measure the cold two-sided path against its previous implementation and exercise installed Git and application file-opening contracts.
