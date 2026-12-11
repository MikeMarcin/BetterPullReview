---
schema: "implement-rfc.card.v1"
id: "BPR-2608"
title: "Speed up the architecture gate and its contract"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2608--BPR-2608--d93462927858.json"}
---

# Speed up the architecture gate and its contract

The owner clarified that BetterPullReview architecture check performance is
the goal. Keep the pinned engine and the behavior established by
[RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md).

- **AC01** The production architecture gate and its serial contract run faster
  on the same source tree and interpreter.
- **AC02** Findings keep their text and order. The gate keeps its source
  coverage, lexer behavior, prefilter control, exit codes and pinned engine
  integrity checks.
