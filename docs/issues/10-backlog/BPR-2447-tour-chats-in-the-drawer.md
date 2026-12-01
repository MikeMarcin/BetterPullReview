---
schema: "implement-rfc.card.v1"
id: "BPR-2447"
title: "The tour's chats are the drawer's Tour tab beside the tour's tab: none yet, the list, one chat; the chat column and the widening are removed"
status: "Backlog"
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
