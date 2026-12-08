---
schema: "implement-rfc.card.v1"
id: "BPR-2547"
title: "Wide font: Settings pages fit without sideways scrolling"
status: "Backlog"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2546--BPR-2549--08d711aefc35.json", "origin": "classified under BPR-2540 on 2026-12-07"}
---

# BPR-2547: Wide font: Settings pages fit without sideways scrolling

Part of [RFC-BPR-0136](../../rfcs/RFC-BPR-0136-hostile-macos-test-runs.md),
from the classification in [[BPR-2540]].

## Defect

"minimum-size Settings does not require sideways scrolling, including long
metadata" (`tests/adapters_qt/settings_window_tests.cpp`) fails with the
platform font stretched:

| Stretch | Page and part |
|---|---|
| 105% | Review: the Finish review, Opening and Reading behaviour card bodies (minimums 578/516/525, 4 px over) |
| 105% | Appearance: `appearanceThemePreviewStrip` (10 px over) |
| 125% | Home & queue: the queue filter row (minimum 418 against 566) |
| 125% | Comments, and Agents & context |

The card and strip minimums are sized to macOS text.

Rows that prove it: `qt_settings_window_scale_{125,150,200}_wide` (disabled
until this card lands; re-enable them here).

## Scope

Let the Settings cards, the theme preview strip and the queue filter row
fit the minimum Settings width with the font they are given (wrap, stack or
narrow), keeping the plain rows passing.

## Acceptance

- `qt_settings_window_scale_*_wide` and the plain rows pass on macOS.
- The owner accepts the changed Settings pages at the wide font in an
  attended look (one Accept/Reject question per page changed).
