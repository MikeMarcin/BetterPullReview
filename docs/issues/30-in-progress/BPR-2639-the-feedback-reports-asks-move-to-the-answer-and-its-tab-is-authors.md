---
schema: "implement-rfc.card.v1"
id: "BPR-2639"
title: "The Feedback report's asks are the wrong questions in the wrong place, its tab follows the author out of Author, and no tab shows how to close it"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2639--BPR-2639--dd22281d6621.json","found_by":"owner, 2026-12-15, rejecting the attended look at BPR-2634 (session 1383867aa474bfce9a9ad3b23425532b, candidate feedback-ask-all): \"These feel like the wrong questions in the wrong place. I would put it as a smaller AI glyph almost like enhance but different next to the answer dropdown in the top right corner where it's asking. Ask for all doesn't sound good either. Like \"Address all\" in blue maybe. I also don't much see the point of ask again for all. And why does this feedback document table follow me out of author into discuss and review? I can't even figure out how to close it.\" And, the same day: \"Please make sure the tour tab also gets that close button if it doesnt have it\"","related_cards":["BPR-2634","BPR-2571","BPR-2446","BPR-2166","BPR-2211"],"related_rfcs":["RFC-BPR-0122","RFC-BPR-0123","RFC-BPR-0133","RFC-BPR-0145"],"frontend_design":"frontend-design:frontend-design loaded before the Qt work"}
acceptance: []
---

# BPR-2639: The Feedback report's asks move to the answer, and its tab is Author's

## What is wrong

[[BPR-2634]] made Feedback a report in a document tab, with **Ask for a
suggestion** on each item and **Ask for all** and **Ask again for all**
beside the counts. The owner rejected the attended look at the last three
(session `1383867aa474bfce9a9ad3b23425532b`, candidate `feedback-ask-all`),
2026-12-15:

> These feel like the wrong questions in the wrong place. I would put it as
> a smaller AI glyph almost like enhance but different next to the answer
> dropdown in the top right corner where it's asking. Ask for all doesn't
> sound good either. Like "Address all" in blue maybe. I also don't much see
> the point of ask again for all.
>
> And why does this feedback document table follow me out of author into
> discuss and review? I can't even figure out how to close it.

And, of the same strip: "Please make sure the tour tab also gets that close
button if it doesnt have it".

Two causes were found for the second paragraph.

- **The tab followed the mode.** Feedback's report is opened as an ordinary
  report tab in the window's one set of document tabs, which Review and
  Author share (both show the comparison page that holds the strip). A
  local draft's mode change only adopted the new mode and applied the
  draft's surface; nothing took Author's document out of the strip, and the
  page was shown whenever its tab was in front, whatever the mode.
- **No tab showed how to close it.** The strip left each tab's close control
  to the platform style. macOS draws a document-mode tab's close button only
  while the pointer is over that tab, on a tab that here spans the whole
  strip. The report's page had no close of its own, where the tour's
  document has Close tour. Close Tab (Ctrl+W, Cmd+W on macOS) worked and is
  not discoverable from the page.

## Change

- **An item's ask is a glyph beside its answer.** A small button, a spark
  with a tick in the agent accent, stands immediately left of each item's
  disposition menu at the card's top right corner, as tall as the menu's
  pill. It is a sibling of Enhance's nib-and-spark and distinct from it and
  from the Agent tab's pair of sparks. Its accessible name and tooltip are
  **Suggest an answer**, then **Suggest an answer again**. While the agent
  is asked about the item it is a stop square, and a press stops the
  question. The Ask for a suggestion button leaves the item's tools row.
- **Address all** replaces Ask for all, at the right end of the counts' row:
  words and glyph in the agent accent on a wash of the accent, not filled,
  so the foot's stage decision stays the page's one filled button. It asks
  about the same items; its tooltip says how many; it reads **Addressing N
  items…** while its request runs.
- **Ask again for all is removed**, with `Again` on the core's plan and
  request and `SuggestionAgain` on the host's question. Nothing else used
  them. An item's own glyph asks about that item again.
- **Accept all (N) stays** in the foot. The asks only propose; taking what
  was proposed is a separate press, and Accept all is the way to take every
  proposal with no further run. It is not folded into Address all, which
  would then both ask and decide.
- **The report's tab is Author's.** `core::decide_feedback_report_tab`
  decides: leaving Author (Overview, Review, Discuss) closes the tab and
  keeps that it was open; returning to Author opens it once; a report the
  author closed stays closed; with no draft on GitHub it closes.
  `core::feedback_report_stands` shows the page in Author alone. The window
  performs the decision through the tab host whenever the Author surface is
  applied or the tabs are published. Opening the report from any mode
  enters Author. Showing code from the report (a cited line, Show lines)
  closes its tab as [[BPR-2634]] has it, and is not undone by the mode.
- **Every document tab has a close control at rest.** The strip draws its
  own cross on each tab (a file's, an agent report's, Feedback's and the
  tour's), on the side the platform closes a tab from, in the tab's own
  ink, with a wash under the pointer. The report's title row ends in
  **Close report**.
- **The tour's tab.** It had the platform's hover-only close control like
  every tab, plus Close tour in its document and Close review tour in the
  Pull Request menu. It now has the same close control at rest. Its
  lifetime across Review and Author is not a leak: RFC-BPR-0133 records the
  owner's decision that "the author who chooses Review with the tab in
  front keeps the tab and its chats", so it is left as it is.

## Acceptance

- AC1. The core plans one item's ask and Address all with no asking again,
  names the two asks, and decides the report tab's lifetime for every
  combination of mode, offer, open and kept.
- AC2. In the window each item's glyph stands beside its disposition at the
  card's top right corner, is named, wears the agent accent and dispatches
  that item's plan; Address all wears the accent on its wash and dispatches
  the plan for the items left; no Ask for a suggestion, Ask for all or Ask
  again for all control exists; no drawer pans.
- AC3. The report's tab and page are gone after choosing Discuss, Review or
  Overview and back on returning to Author when the report was open; a
  report the author closed stays closed; the tab's close control, Close
  report and Close Tab each close it; Open Feedback Report opens it again,
  from any mode in Author.
- AC4. The tour's tab has the close control at rest; it closes the tab, and
  Prepare review tour opens it again.
- AC5. The composed course with the Fixture agent runs one item's ask and
  Address all as one read-only run each, and an item's ask again replaces
  only that item's suggestion and changes no decision.
- AC6. RFC-BPR-0122, RFC-BPR-0123, RFC-BPR-0145 and the product contract
  carry the owner's note; the BPR-2634 card records the rejection; the
  documentation gate, clang-format 22 and clang-tidy pass.
