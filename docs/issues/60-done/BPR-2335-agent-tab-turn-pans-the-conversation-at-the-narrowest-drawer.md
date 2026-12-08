---
schema: "implement-rfc.card.v1"
id: "BPR-2335"
title: "An Agent tab turn makes the conversation pan sideways at the drawer's narrowest width"
status: "Done"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","origin":"BPR-2331's summary test, 2026-11-20","reservation":"docs/issues/_reservations/BPR-2335--BPR-2335--811f07397c0a.json","related_cards":["BPR-2331"],"acceptance":["AC1","AC2"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"22ee13294","evidence":{"kind":"command","detail":"ctest -R 'qt_drawer_surfaces_fit_scale_|qt_agent_report_summary_': 7/7 passed (scale 100/125/200 and the native look). test_the_agent_tab_with_answered_turns_fits drags the conversations drawer to 280 and 760 over an answered turn, a report turn with its summary and held cards, and a turn with a finding card, with the application font as it is and 1.6 times, in all four themes. Red before the fix: the four larger-font 280 states failed, content 263 wide in a 262 px viewport. qt_agent_report_summary no longer prints that the conversation pans."}},{"criterion":"AC2","outcome":"pass","revision":"22ee13294","evidence":{"kind":"command","detail":"qt_drawer_surfaces_fit_scale_100/125/200 run test_the_agent_tab_with_answered_turns_fits (tests/adapters_qt/drawer_surfaces_fit_tests.cpp); all three passed."}}]
---

# BPR-2335: An Agent tab turn makes the conversation pan sideways at the drawer's narrowest width

## Found

While [[BPR-2331]]'s summary test measured the Agent tab at the
conversations drawer's narrowest width (280 points, offscreen, macOS), the
conversation scroll area (`agentConversationScroll`) had a horizontal range
of 5 points: its content needed 267 points of a 262 point viewport. At a
1.6 times application font it needed 69 points more. The Qt adapter's rule
is that no drawer ever pans sideways (`src/adapters/qt/AGENTS.md`).

It is not the report summary or the finding cards: with the summary hidden,
and with each shown card hidden in turn, the content still needed 267
points. Hiding single widgets did not lower it, so more than one turn part
(each turn's reply needs about 243 points) holds it there. The likely
holders are a reply's controls row (Copy, Keep local, Draft comment, the
time) and the question bubble; not yet confirmed.

`qt_drawer_surfaces_fit_scale_100/125/200` checks every drawer tab at its
narrowest, but not an Agent tab holding answered turns.

## Acceptance

- AC1. An Agent tab with an answered turn, a report turn and a turn with a
  finding card has no horizontal range at the conversations drawer's
  narrowest width, at 1.0, 1.25 and 2.0 scale, and with a larger
  application font (rows wrap, as `detail::wrapping_row` does).
- AC2. `qt_drawer_surfaces_fit_scale_*` covers the Agent tab with answered
  turns.

## Closeout 2026-12-07

What held the conversation at the time of closing was the report's summary
alone: the 1.0-font overflow the card recorded (267 of 262) was already gone,
and at 1.6 times the font the summary's compact donut beside its legend
needed 217 px of the reply's 216, so the content was 263 in a 262 px
viewport. The ring now takes the room the legend leaves, down to
`report_tally_pie::least_diameter` (36), and keeps the 56 and 72 px sizes
where they fit (`22ee13294`). The fit course drags the drawer live rather
than building the window at its width, because a window built at 280 with
the larger font did not show it, and its pan diagnosis now adds the right
margins of the layouts that hold a part, so a failure like this one names
the part. The donut at 1.6 times is 55 px instead of 56; no look was asked
for a 1 px change inside the accepted summary.
