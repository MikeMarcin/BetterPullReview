---
schema: "implement-rfc.card.v1"
id: "BPR-2688"
title: "Cmd+Q quits from the feedback report"
status: "Ready"
rfcs: []
depends_on: ["BPR-2683"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2688--BPR-2688--248435515ede.json"}
---

# BPR-2688: Cmd+Q quits from the feedback report

The owner reported this on the BPR-2683 look (`launch-implement-answer.py`, the answer box in the Address feedback report): "cmd+q wasnt closing the app anymore."

Find out whether this is a frozen-build or launcher quirk, or a real defect. Suspects:
- BPR-2683's keep-focus rebuild (`kept_scroll_place`) or its Return handling swallowing the shortcut;
- an event filter or a modal state.

Reproduce it in a test, fix it, and make sure Quit works from every report field.
