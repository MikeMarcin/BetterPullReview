---
schema: "implement-rfc.card.v1"
id: "BPR-2598"
title: "One Discuss bar in Tree and Cards"
status: "Done"
rfcs: ["RFC-BPR-0146"]
depends_on: []
metadata: {"criteria":["AC19","AC10"],"milestone_plan":{"id":"discuss-absorbs-threads-v1","path":"docs/rfcs/plans/discuss-absorbs-threads-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2598--BPR-2598--625eed5b162b.json"}
acceptance: [{"criterion":"AC19","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"bpr-2576-v5-one-bar, find-keys and cards-keys accepted (session 888cd7566fc29f49c8716df4db2a95de)"}},{"criterion":"AC10","outcome":"pass","revision":"a18e7980f","evidence":{"kind":"observation","detail":"the Stage 1 one-bar look accepted on v005"}}]
---

# One Discuss bar in Tree and Cards

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0146](../../rfcs/RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md),
second owner amendment of 2026-12-09 ("Discuss's one bar, ⌘F, Space"),
criterion `AC19`.

The owner, handing back the tree look on 2026-12-09: "the top bar on each
mode needs to be further unified, I think it should be mostly the same maybe
even entirely the same." Then, correcting a reading that took it for every
mode's bar: "no you got it wrong and mixed up" / "the top bar im talking
about is the one for cards and tree under discuss". The user, the same day:
"BPR-2598 was meant to be about the discuss bars."

Filed first as "One bar in Overview and Author" from that misreading; it
never touched Overview's or Author's bar and now holds the owner's meaning.

- Discuss's bar is one widget, moved to the layout shown: the same controls
  in the same order and places, the same styling and states in Tree and in
  Cards, so ⌘J changes nothing on it. Order: `core::discuss_bar_items`.
- Every way the two bars differed (the RFC's table) is gone: Find a thread,
  Only this file, the chips, Hide bots, Threads you're in, Replies to you,
  Label, Show, the counts, Clear filters, Collapse all and Expand all, and
  one Tree | Cards switch, in both.
- Each filter on it filters both layouts; Collapse all and Expand all are
  Overview's double-chevron icons, one shared control (`expansion_buttons`).
- Overview's, Review's and Author's bars are unchanged.

Delivered with [[BPR-2576]]'s round of 2026-12-09; the card ends in the owner
look "Discuss's bar is the same in Tree and Cards", with Tree's and Cards'
renders of the bar stacked.

## Intended verification

`discuss_one_page_public_path` compares the bar in both layouts, in four
themes and three widths: the same widget, the same shown controls in the
same order and places, one size; `setup_destination_public_path_tests`
checks Find a thread first and the switch at the right end.

## Progress

- 2026-12-09: rescoped to Discuss's bar at the user's word and delivered in
  [[BPR-2576]]'s round; parked on the owner's look.
- 2026-12-09: the owner accepted `bpr-2576-v5-one-bar` ("Discuss's bar is
  the same in Tree and Cards") in session `888cd756…` on the frozen build
  of `d8b164b48`, with no note, together with `-find-keys` (⌘F) and
  `-cards-keys` (Space toggles). AC19 is met: the look, and
  `application_discuss_one_page_public_path_*` comparing the bar in both
  layouts at 1440, 1100 and 820 in four themes. AC10 is met for this card
  by that look.
