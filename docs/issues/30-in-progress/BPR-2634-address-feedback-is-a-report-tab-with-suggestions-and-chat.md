---
schema: "implement-rfc.card.v1"
id: "BPR-2634"
title: "Address feedback is cramped in Author's drawer: make it a report in a document tab, with Ask for a suggestion on each item, one Ask for all, and a chat about each item as the review report has"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"design","reservation":"docs/issues/_reservations/BPR-2634--BPR-2634--351d320a1a07.json","found_by":"owner, 2026-12-15: \"for address feedback I'm finding the drawer super constraining, I have to scroll forever to get to the bottom, I think it needs to move to a document tab report style. I also feel like there needs to be a way to ask agent for a suggestion on each item if we should resolve it as fix, reply only, wont fix etc, and the option to chat about them like we can in the pr review report.\" And of the suggestions: \"Should also be one ask for all\"","related_cards":["BPR-2105","BPR-2106","BPR-2108","BPR-2571","BPR-2607","BPR-2632","BPR-2633"],"related_rfcs":["RFC-BPR-0122","RFC-BPR-0123","RFC-BPR-0128","RFC-BPR-0145"],"frontend_design":"frontend-design:frontend-design loaded before the Qt work"}
acceptance: []
---

# BPR-2634: Address feedback is a report tab, with suggestions and chat

## What is wrong

Feedback is a tab of Author's right drawer ([[BPR-2105]], [[BPR-2607]]). A
returned pull request has many conversations, each with its posts, the
agent's proposal, the fix report and the reply, and the drawer is a few
hundred pixels wide. The owner, 2026-12-15:

> for address feedback I'm finding the drawer super constraining, I have to
> scroll forever to get to the bottom, I think it needs to move to a
> document tab report style. I also feel like there needs to be a way to ask
> agent for a suggestion on each item if we should resolve it as fix, reply
> only, wont fix etc, and the option to chat about them like we can in the
> pr review report.

And of the suggestions: "Should also be one ask for all".

## Change

- **A report in a document tab.** Feedback opens as a report's tab where the
  comparison stands, as an agent's review report does (RFC-BPR-0128): the
  stage and its decision at the top and foot, one readable item per
  conversation, review or failed check at a reading measure, and the page's
  own scroll. Author's Feedback drawer tab keeps a short summary and **Open
  Feedback Report**. Beside the report the drawer holds its chats, as beside
  a review report.
- **Ask for a suggestion**, on each item: the agent recommends Fix, Reply
  only, Won't change, Already addressed (a failed check: Fix or Not from
  this change) or Needs your answer, with its reason. It is a proposal of
  the draft's evaluation for that item alone, so **Accept** takes it and the
  disposition menu chooses another. The other items' suggestions stay.
- **Ask for all**, on the report: one request for every open item with no
  disposition and no current suggestion. Items that have either are passed
  over; **Ask again for all**, a second button beside it, asks about every
  open item and still changes no disposition.
- **Chat**, on each item: the side chat about one review item the review
  report has, in the drawer beside the report. Draft reply's Use keeps the
  reply as the item's draft reply. Nothing is posted.
- The core decides: what an ask covers and passes over, the request's
  identity, which answer is taken, and how a suggestion joins the
  evaluation. The local draft's host runs the read-only question. Qt
  presents and sends intents.

## Acceptance

- AC1. The core plans a suggestion for one item and for all (passing over
  items with a disposition or a current suggestion unless asked again),
  mints one request identity per ask, takes only the answer of the request
  in force, and merges the proposals into the draft's evaluation without
  dropping the other items'.
- AC2. The host asks the agent one read-only question for a request, shows
  the request while it runs, and keeps its answer by the core's merge; a
  stopped or failed run leaves the evaluation as it was.
- AC3. Address feedback opens the report's tab; the report shows each item
  at the page's width; Author's Feedback tab opens it again; the drawer
  beside it holds its chats; and no drawer pans.
- AC4. Ask for a suggestion, Ask for all and Chat each dispatch from the
  report, with the Fixture agent in the composed course; Accept and the
  disposition menu still decide.
- AC5. RFC-BPR-0122, RFC-BPR-0123, RFC-BPR-0145 and the product contract
  carry the owner correction; the documentation gate, clang-format 22 and clang-tidy pass.
