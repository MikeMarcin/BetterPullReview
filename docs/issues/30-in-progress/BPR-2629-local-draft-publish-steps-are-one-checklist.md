---
schema: "implement-rfc.card.v1"
id: "BPR-2629"
title: "A local draft's Workflow drawer shows push and create twice, once as checklist rows and once as a publish area below them: make them one checklist, each step with its own state, button and trouble"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2629--BPR-2629--7908ca7f7e9a.json","kind":"design","found_by":"UX pass over Author, 2026-12-14: the Workflow drawer of an unpublished local draft says the push and the creation twice, with two headlines, two pushes and two ways to read GitHub","owner_decision":"2026-12-14, of three mockups (A one checklist, B and C): \"Build A\". Told with the question: Push reads GitHub when it finishes, Compare with GitHub and Check GitHub become one button, and the headline stops saying Ready while a push is needed","related_cards":["BPR-2196","BPR-2507","BPR-2508","BPR-2511"],"related_rfcs":["RFC-BPR-0111","RFC-BPR-0112"],"frontend_design":"frontend-design:frontend-design loaded before the mockups"}
acceptance: []
---

# BPR-2629: A local draft's publish steps are one checklist

## What is wrong

Author's Workflow drawer, for a local draft that is not on GitHub, holds two
areas about the same two steps. The checklist ([[BPR-2196]]) has "Branch is
on GitHub" and "Create the draft pull request" rows; under it the publish
area (RFC-BPR-0111) has its own headline, its own step list with the same two
steps, its own push to run by hand, Check GitHub and Create Draft PR. The
checklist says "Ready" while the branch is not pushed, and a push made from
the checklist is not seen by the area until Check GitHub is pressed.

## The accepted design

Design A of three, "One checklist": each step is one row with its own state,
its own button and its own trouble. "What is sent" folds out under the create
step and is open when the draft is ready to create. The publish area under
the checklist goes away. The mockups and the decisions table land with the
change, in `docs/design/local-draft-publish-steps-v1/`.

It changes where earlier accepted pieces stand, not what they do: the
checklist above the publish steps ([[BPR-2196]]), the publish steps' own step
list (RFC-BPR-0111, "In the pull request window") and the two places Show
command was offered ([[BPR-2508]], [[BPR-2511]]).

## Acceptance

- AC1. An unpublished local draft's Workflow drawer shows push and create
  once each, as checklist rows; no second area repeats them.
- AC2. Nothing the publish area could do is lost: Push, Show command with
  Copy when the author must push by hand, Check GitHub / Check Again, Create
  Draft PR, the refused and lost-answer messages with their next step, Link
  to this draft for a pull request already open, What is sent, and the linked
  pull request's address.
- AC3. A push from the drawer reads GitHub when it finishes, so the create
  step becomes ready without another press.
- AC4. The headline says where the draft stands: not on GitHub, ready to
  create, not known yet, or open already from this branch. It does not say
  Ready while a push is needed.
- AC5. One button reads GitHub's branch; Compare with GitHub and Check GitHub
  are not both offered on a local draft.
- AC6. A workflow's own publisher (RFC-BPR-0112) keeps its Hand Off Plan row,
  and a draft associated with a pull request opened from GitHub is still
  offered no publish steps ([[BPR-2507]]).
- AC7. The drawer fits at 280 px and wide, at 100, 125 and 200, in each
  theme, and keyboard focus stays in the row a press was made from.
