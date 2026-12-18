---
schema: "implement-rfc.card.v1"
id: "BPR-2691"
title: "A published pull request is not called a draft in Workflow or Home"
status: "Ready"
rfcs: []
depends_on: ["BPR-2684"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2691--BPR-2691--9aa93dbbaad6.json"}
---

# BPR-2691: A published pull request is not called a draft in Workflow or Home

BPR-2684 left two wording leftovers. The owner asked for a card.

- For an open (non-draft) pull request with a local worktree, the Workflow drawer still reads "Draft pull request #418 … Ready" and a step says "The draft pull request is on GitHub". Say "Pull request" unless GitHub's draft flag is set.
- Home's "In preparation" rows still say "Local draft" for pull requests that are on GitHub. Only a true local draft says "Local", and in the chip style BPR-2684 introduced.

Core decides the words, using BPR-2684's `window_subject_of` and `decide_title_identity`.
