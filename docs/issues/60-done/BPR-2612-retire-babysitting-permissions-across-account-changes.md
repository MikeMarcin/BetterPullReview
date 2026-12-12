---
schema: "implement-rfc.card.v1"
id: "BPR-2612"
title: "Retire babysitting permissions across account changes"
status: "Done"
rfcs: ["RFC-BPR-0139"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A3"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"8d9e3b2189b0ce43cfcb0a98de60c1f8f5d96ec9","evidence":{"kind":"command","detail":"macOS dev CTest passed application_babysitting_host including sign-out and same-account return, an intervening account, and both automatic actions."}}]
---

# Retire babysitting permissions across account changes

Review A3 at `75e0879dd`.

**Reproduced with the application host and a fixture provider.** Enable reruns under A, sign out, sign in as B, sign out, then return to A. While B was active the host retained A’s rerun option. On return to A, it reissued the grant and sent one rerun request to the fixture provider without a fresh opt-in. The request was under A. There was no request under B.

## Acceptance

- **AC01** An intervening account ends the previous grants even through sign-out. Returning directly to the same account retains its options.
