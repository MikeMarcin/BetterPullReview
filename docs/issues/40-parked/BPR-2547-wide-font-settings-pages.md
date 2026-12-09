---
schema: "implement-rfc.card.v1"
id: "BPR-2547"
title: "Wide font: Settings pages fit without sideways scrolling"
status: "Parked"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["mac"]
parked_on: "human-review"
metadata: {"reservation": "docs/issues/_reservations/BPR-2546--BPR-2549--08d711aefc35.json", "origin": "classified under BPR-2540 on 2026-12-07"}
acceptance: [{"criterion": "qt_settings_window_scale_*_wide and the plain rows pass on macOS", "outcome": "pass", "revision": "3ba4fdbb4 + the BPR-2547 commit", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-09: ctest --preset dev -R '^qt_settings_window' -> 7/7 passed (qt_settings_window_scale_{125,150,200} and _wide, re-enabled here; qt_settings_window). Before the change the stretched run scrolled sideways on Home & queue (213 px), Review (236), Comments (132), Appearance (234) and Agents (20). At the platform font every widget of every Settings page has the geometry it had before (a per-widget geometry dump compared old and new), apart from the Appearance type specimen's container height, whose children are unmoved; the new check 'at the platform's font each Review and Comments row keeps its controls beside its name' holds it."}}, {"criterion": "The owner accepts the changed Settings pages at the wide font", "outcome": "pending", "revision": "3ba4fdbb4 + the BPR-2547 commit", "evidence": {"kind": "observation", "detail": "Waiting on an attended look, one Accept/Reject question per changed page (Home & queue, Review, Comments, Appearance, Agents), prepared by the coordinator from renders at BPR_TEST_FONT_STRETCH=125."}}]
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

## Resolution (2026-12-09)

Every overflow came from a row laid out as one fixed line, budgeted to macOS
text. Each now keeps its words by wrapping or stacking, and is unchanged at the
platform font:

- Review and Comments rows (`addGroup`): a new `detail::name_controls_row`
  (`src/adapters/qt/src/name_controls_row.{hpp,cpp}`). The name gives up its
  180 px column down to its own words first, as the box layout did; then the
  choices wrap beside the name (each row's choices are a `wrapping_row`);
  only when the name and the widest choice do not fit side by side does the
  name stand above them. Finishing a review's three boxes wrap with the info
  glyph kept beside the last.
- Home & queue: the Queue defaults form wraps a selector under its name
  (`QFormLayout::WrapLongRows`); the observer rule controls are a
  `wrapping_row` whose pattern field narrows before the row wraps
  (`wrapping_row::set_expanders_yield`, new and opt-in).
- Appearance: a card title wraps beside its header's buttons
  (`settings_card_title`, one line while it fits); the Type card's rows and
  specimen are a `name_controls_row`, the specimen going under the rows when
  both do not fit. The theme preview strip was never the overflow: it scrolls
  inside its own well; the 10 px came from the Type card.
- Agents: the two "Remove … unused for" boxes and their days are a
  trailing `wrapping_row`; "Remove every agent and set up again" wraps.

