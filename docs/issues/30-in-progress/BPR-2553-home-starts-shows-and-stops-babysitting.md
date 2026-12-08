---
schema: "implement-rfc.card.v1"
id: "BPR-2553"
title: "Home starts, shows and stops babysitting"
status: "In Progress"
rfcs: ["RFC-BPR-0138"]
depends_on: ["BPR-2551", "BPR-2552"]
metadata: {"criteria":["AC01","AC08","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0003-home-starts-shows-and-stops-babysitting.md"}
---

# Home starts, shows and stops babysitting

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0138](../../rfcs/RFC-BPR-0138-babysit-a-pull-request-from-home.md), criteria `AC01`, `AC08`, `AC09`, `AC10`.

Qt adapter. Babysit and Stop babysitting on the Home row menu and the Pull Request menu; the refusal of a ninth; the row's mark and sentence; the activity log opened from the mark, with the line at my last look; the Babysat filter and the header count; Babysitting options… with the raises it offers and the waiting time; the Settings defaults; and Home's paused state. A design round comes first: candidates for the mark, the row and the log, judged by the owner before the Qt work. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Qt tests for the menus, the row and the log through the composed window, chosen by composition and not by subsystem. The owner's look (AC10) is an attended review on a frozen tests-on build whose fixture serves authored pull requests of which some are babysat, with a log already holding quiet notes and raises; one question per criterion, including one for the label.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
