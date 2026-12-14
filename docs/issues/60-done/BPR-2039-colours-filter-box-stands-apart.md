---
schema: "implement-rfc.card.v1"
id: "BPR-2039"
title: "Set the Colours page's filter box apart from its description"
status: "Done"
rfcs: ["RFC-BPR-0034"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2038--BPR-2039--0af453354534.json","origin":"owner note on the accepted BPR-2000-agent-accent look, attended session fd2f7fdb4d5b89ca67e9793084a68d04, decision e8d273c6 (event 68)"}
depends_on: []
acceptance: [{"criterion": "The filter stands apart from the description: a card gap (12) between the description's bottom and the field's top, in Light, Dark, High contrast light and High contrast dark", "outcome": "pass", "revision": "7f296edc6", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: test_the_colours_filter_stands_apart in qt_appearance_settings_panel prints 'bpr-2039 description-to-filter gap=12' for all four themes; on the parent commit the same test printed gap=0 and failed. ctest -R '^qt_appearance_settings_panel$' passes; run_test_suite.py --tests-regex '^qt_appearance_settings_panel$' --jitter-seed 2039 --time-scale 3 --contend 2 --font-stretch 125 passes."}}, {"criterion": "The field reads as a search by its shape: it leads with the magnifier Settings' search wears, in the theme's placeholder ink, redrawn when the theme changes; its name and placeholder stay 'Filter roles'", "outcome": "pass", "revision": "7f296edc6", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: the same test finds appearanceColourFilterIcon as a leading action and reads its ink equal to the palette's PlaceholderText in all four themes (#6e7174, #858789, #6e6e6e, #828282), and again after a Light-to-Dark apply_to. qt_settings_window and its six scale rows pass on the shared detail::magnifier_icon."}}, {"criterion": "Neighbouring gates", "outcome": "pass", "revision": "7f296edc6", "evidence": {"kind": "command", "detail": "macOS dev tree, 2026-12-10: format_check clean on the 7 touched C++ files; tidy.py --warnings-as-errors clean on the touched translation units; verify_test_waits OK; architecture_boundaries passes; verify_documentation DOCUMENTATION_OK."}}, {"criterion": "The owner accepts the Colours filter as drawn", "outcome": "pass", "revision": "7f296edc6", "evidence": {"kind": "observation", "detail": "Owner accepted in attended review session 6f2afb4901df1d0f59fc957fc1b585a3 (2026-12-11), frozen build and before/after renders in all eight theme pairs."}}]
---

# Set the Colours page's filter box apart from its description

## Scope and acceptance

The owner accepted the agent accent ([[BPR-2000]]) and noted, on
Appearance › Colours for Dark:

> The description and filter box kind of blend together, took me a second to
> find the filter.

The line "Edits change Dark only. Each theme keeps its own colours." sits
directly on the "Filter roles" field with the same grey and no gap, so the
field reads as more description. Give the filter box its own visible field
and spacing so it is found at a glance in Light, Dark and the high-contrast
variants. The owner accepts the result on a frozen build. Load
frontend-design before the Qt work.

Not scheduled in any milestone; a follow-up to the `agent-tab-asks` look.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. colour_role_list.cpp:147-151 and appearance_settings_panel.cpp:1864 are unchanged since a54274992 (2026-09-15).
This is a read-only tracker audit: it changes no status, folder or metadata.

## Result (2026-12-10)

Implemented in 7f296edc6 (rebased from ea340a0d7 onto main; the diff is byte-identical). `frontend-design:frontend-design` was loaded first.
The change adds no colour and no QSS. It changes only the layout and adds an icon.

- **Gap.** The description belongs to the card's title and the filter to the
  list, so `appearance_settings_panel` puts a card gap (`settings_card_gap`,
  12) between them. The field keeps its 6 above the list, so it now reads
  with the list and not as part of the description.
- **Magnifier.** The field leads with the magnifier Settings' sidebar search
  wears (`QLineEdit::LeadingPosition`, `appearanceColourFilterIcon`), in the
  palette's placeholder ink, redrawn on `PaletteChange`. The list reads its
  own palette there: Qt tells a widget of a change before its children, so
  the field's palette is still the old one at that moment. The drawing moves
  out of `settings_window.cpp` into one `detail::magnifier_icon`
  (`src/magnifier_icon.hpp`), which both fields use.
- **Rejected alternative.** A label above the field would be one more line of
  grey text, which was the complaint.

Renders are drawn by the test executable with `--colours-filter-captures` and
`BPR_COLOURS_FILTER_CAPTURE_DIR`, under `QT_QPA_PLATFORM=cocoa
BPR_NATIVE_LOOK=1 BPR_NATIVE_LOOK_SCHEME=light|dark` (QMacStyle, off screen),
for the parent commit (before) and ea340a0d7 (after), in all four themes.

## Owner look

One question: **Accept or Reject the Colours filter as drawn** (the gap below
the description and the leading magnifier), in Settings › Appearance ›
Colours, in Dark and the other themes.

Frozen build: `scripts/freeze_attended_build.py freeze --name
bpr-2039-colours-filter-v001 --fixture nested-folders-v1
--open-pull-request`, root `/Users/jaeger/bpr-2039-colours-filter-v001.g1v4m_wi`,
launch `python3 /Users/jaeger/bpr-2039-colours-filter-v001.g1v4m_wi/launch.py`.
Its session line: "Frozen from ea340a0d7e35 “BPR-2039: set the Colours filter
apart from its description” (2026-12-10T19:46:37-08:00), HEAD of
worktree-agent-aeb3a358173b867ba at freeze." `better_pull_review` SHA-256
`f02abb6c2b1e1e0fd30c64ba4d7be0635588d6254653f588f7273c6fafd90907`. Its
`--check` reached `ATTENDED_PULL_REQUEST_OPENED` with the Fixture agent and
started no real agent. The look opens bpr-fixtures/nested-folders#21; the
owner opens Settings › Appearance, chooses Dark, and looks at Colours.
