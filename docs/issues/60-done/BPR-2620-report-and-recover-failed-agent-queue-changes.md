---
schema: "implement-rfc.card.v1"
id: "BPR-2620"
title: "Report and recover failed agent queue changes"
status: "Done"
rfcs: ["RFC-BPR-0126"]
depends_on: []
priority: "P2"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A11"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"56ca5a5589bc6c8f71be79970e013a3ef31ed80c","evidence":{"kind":"command","detail":"macOS dev CTest passed application_agent_queue_host, application_agent_queue_handoff, restart and two-window paths. Refused removals restore saved rows, failed edits release holds and pause, and a late failure cannot overwrite a newer save. The two-window path also passed under jitter seed 2614 with 125% font stretch."}}]
---

# Report and recover failed agent queue changes

Review A11 at `75e0879dd`.

**Reproduced with the production queue host and a store that refuses writes.** Enqueue and save an item while the runner is busy. Make storage refuse subsequent writes. Withdraw the item, drain both lanes, then reload from the same store. Withdrawal returned success and the current queue had zero entries. The restored queue had one. Restoration pauses the queue, so this did not send an agent request.

## Acceptance

- **AC01** A refused queue save cannot silently confirm a removal or edit. Preserve the durable state across a restart and later operations.
