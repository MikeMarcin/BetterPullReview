---
schema: "implement-rfc.card.v1"
id: "BPR-2607"
title: "Evaluate feedback: select items on the Feedback page, and code references in the agent's reason and plan open the lines"
status: "Backlog"
rfcs: []
depends_on: ["BPR-2108"]
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"follow-up","origin":"coordinator, 2026-12-10: a duplicate BPR-2108 implementation (local branch archive/bpr-2108-duplicate, Qt commit e281cb4a3) had two parts main's BPR-2108 lacks","related_cards":["BPR-2108","BPR-2571"]}
acceptance: []
---

# BPR-2607: Select items and code-reference links in Evaluate feedback

BPR-2108 landed on main from another lane. Its card asks for "open or
selected items" and for the agent's "reason with code refs as links". Main's
core accepts selected items, but its Feedback page offers no way to select
one, and code references in the agent's reason and plan are plain text.

A second implementation (local branch `archive/bpr-2108-duplicate`, Qt
commit `e281cb4a3`, `src/adapters/qt/src/workbench_window_address_feedback.cpp`)
had both. Port them onto main's implementation; do not merge that branch.

## Acceptance

- AC1. Each item on the Feedback page has a Select control; Evaluate
  feedback runs on the selected items when any are selected, and on the open
  items otherwise.
- AC2. A `path:line` or `path:line-line` in the agent's reason or plan is a
  link that opens those lines of the candidate; Qt names a place in a list,
  not a URL.
- AC3. The Evaluate feedback public-path course covers both; the documentation
  gate and `architecture_boundaries` pass.
- AC4. If a further turn replays rather than resumes the session, it still
  carries the reviewers' quoted words (noted on the duplicate's report), or
  the card records why not.
