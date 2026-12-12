---
schema: "implement-rfc.card.v1"
id: "BPR-2619"
title: "Keep missing final newlines significant in reviewed updates"
status: "In Progress"
rfcs: ["RFC-BPR-0140"]
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A10"}
---

# Keep missing final newlines significant in reviewed updates

Review A10 at `75e0879dd`.

**Reproduced with the product diff engine.** Keep the same base ending in `old\n`. Change the reviewed head’s final `new\n` to `new` without a terminator. With exact line endings, the classifier returned both `Changed=true` and `same_shown_change`. The receipt carry-over path keeps read and acceptance state when given that reason.

## Acceptance

- **AC01** Distinguish line termination from LF and CRLF in exact and normalized comparisons. A changed final newline reopens the receipt.
