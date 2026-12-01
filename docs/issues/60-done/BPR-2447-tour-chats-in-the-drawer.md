---
schema: "implement-rfc.card.v1"
id: "BPR-2447"
title: "The tour's chats are the drawer's Tour tab beside the tour's tab: none yet, the list, one chat; the chat column and the widening are removed"
status: "Done"
rfcs: ["RFC-BPR-0133"]
depends_on: ["BPR-2446", "BPR-2443"]
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"ux","mandate_revision":"v0-5-0-prerelease-targets-r1","reservation":"docs/issues/_reservations/BPR-2445--BPR-2453--2decdf27c515.json","stage":"2","covers":["AC03","AC06"],"origin":"RFC-BPR-0133; owner, 2026-12-01, attended review 017a037d3aeb753a0c549dc1aecc3ea0"}
---

# BPR-2447: The tour's chats are the drawer's Tour tab beside the tour's tab: none yet, the list, one chat; the chat column and the widening are removed

[RFC-BPR-0133](../../rfcs/RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md), stage 2; covers AC03, AC06.

## Scope

- Beside the tour's tab the drawer's Tour tab holds the tour's chats in the
  component a report's chats use (`report_chats_drawer`, [[BPR-2443]]):
  none yet, a row for each part that has a chat in the tour's order with the
  whole tour first, or the one `tour_side_chat`, whose Close returns to the
  list.
- A part's chat toggle opens the drawer, turns it to Tour and shows that
  part's chat with the keyboard in its composer; the toggle on the open
  part closes it to the list; going to another stop while a chat is open
  brings that stop's chat.
- A row says the part, its place and questions, what is new in the agent's
  accent and the last thing said (`core::plan_tour_chats`).
- Removed: the chat column inside the Tour tab, its splitter, the 740 px
  widening (`tour_chat_wide`, `TourChatWidth`), the layout record's
  chat-column split; a saved drawer width above the ordinary limit is
  clamped.

## Acceptance

- **AC1:** Qt tests: the three pages, a row opening its chat with its
  turns, the unread mark, the drawer's width unchanged by any of them.
- **AC2:** the fit sweep holds the three pages at the drawer's narrowest
  and a wide width.

## Evidence

Landed 2026-12-01 on the implementing lane, as one change with
[[BPR-2446]] (see its evidence for how the slices were verified together).

- The one `tour_side_chat` stands in a second `report_chats_drawer`
  (`report_chats_words` gives it the tour's words: "Chats about this tour",
  "No chats yet. Press the chat button on the tour or on a stop to start
  one; it opens here."), the page of the drawer's Tour tab beside the
  tour's tab. Its page and rows are core's (`decide_tour_chats_page`,
  `plan_tour_chats`): the whole tour first, stops in the tour's order, the
  chats of removed stops last, a row marked new when an answer arrived
  unseen.
- Removed: the chat column, its splitter (`workbenchTourChatSplit`), the
  drawer's wider range for it and every width the window kept for it. One
  range for the drawer; opening or closing a chat changes no width. Expand
  on a chat ([[BPR-2455]], merged from main) is the one widening, and
  Restore puts the drawer back.
- **AC1:** `qt_tour_chat_in_tab` (the three pages, a row opening its chat
  with its turns, the unread mark, the drawer's width unchanged),
  `qt_tour_side_chat`, `qt_chat_expansion_scale_100/200` (the tour's chat
  expanded from the drawer and restored) and `core_tour_authoring` pass.
- **AC2:** `qt_drawer_surfaces_fit_scale_100/125/200` hold the empty page
  and the list at the narrowest and a wide width in all four themes;
  `application_composed_drawer_fit_scale_100` holds `tour-chats-empty`,
  every `tour-stop-chat-*` and `tour-whole-chat-*` state and
  `tour-chats-list` at 280, 300, 340 and 420.
