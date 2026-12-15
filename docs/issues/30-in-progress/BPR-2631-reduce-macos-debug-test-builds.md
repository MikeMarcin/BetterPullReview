---
schema: "implement-rfc.card.v1"
id: "BPR-2631"
title: "Reduce the space used by macOS Debug test builds"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2631--BPR-2631--e22575432c13.json","kind":"tooling"}
---

# Reduce the space used by macOS Debug test builds

The owner's concurrent worktrees have reached 40–72 GB apiece. The Mac
has twice run down to 1 GB free or less. Keep all existing build trees
read-only. Work on a separate branch and check free space before building.

## Acceptance

- AC1. Measure the largest directories and identify the outputs responsible.
- AC2. Reduce the default output while preserving test coverage and packaging.
- AC3. Compare sizes on a fresh build for the same targets and run focused checks.
