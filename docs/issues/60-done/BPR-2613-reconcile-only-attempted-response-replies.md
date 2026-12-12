---
schema: "implement-rfc.card.v1"
id: "BPR-2613"
title: "Reconcile only attempted response replies"
status: "Done"
rfcs: ["RFC-BPR-0124"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A4"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"dfb5f2c4997132f36d2497f4e218f45125e9007d","evidence":{"kind":"command","detail":"macOS dev CTest passed core_feedback_response and application_feedback_response_desktop_public_path. The desktop course passed again with jitter seed 2614 and 125% font stretch. The application_feedback_response_contract fixture recovered a lost reply. Core tests reject earlier identical comments, deleted posts, unattempted or changed drafts, missing suffixes and different authors. Settlement uses the attempted revision."}}]
---

# Reconcile only attempted response replies

Review A4 at `75e0879dd`.

**Core behavior reproduced, GitHub read and draft settlement traced in source.** Consider a thread where the author previously wrote “Done.” A new response uses the same words, the commit hook refuses the commit before any reply is attempted, and the draft is edited. On Resume, any same-author comment containing the original body or the body with its commit suffix qualifies as a match. The read loop even examines replies that never ran.

## Acceptance

- **AC01** An old comment cannot stand in for an unattempted reply. A lost answer can be reconciled without overwriting an edited draft.
