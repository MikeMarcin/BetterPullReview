---
schema: "implement-rfc.card.v1"
id: "BPR-2629"
title: "A local draft's Workflow drawer shows push and create twice, once as checklist rows and once as a publish area below them: make them one checklist, each step with its own state, button and trouble"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2629--BPR-2629--7908ca7f7e9a.json","kind":"design","found_by":"UX pass over Author, 2026-12-14: the Workflow drawer of an unpublished local draft says the push and the creation twice, with two headlines, two pushes and two ways to read GitHub","owner_decision":"2026-12-14, of three mockups (A one checklist, B and C): \"Build A\". Told with the question: Push reads GitHub when it finishes, Compare with GitHub and Check GitHub become one button, and the headline stops saying Ready while a push is needed","related_cards":["BPR-2196","BPR-2507","BPR-2508","BPR-2511"],"related_rfcs":["RFC-BPR-0111","RFC-BPR-0112"],"frontend_design":"frontend-design:frontend-design loaded before the mockups"}
acceptance: [{"criterion": "AC1: push and create appear once each, as checklist rows", "outcome": "pass", "revision": "9668e27cb", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_draft_window|qt_local_draft_window_native_look)$'", "detail": "the_publish_steps_are_one_checklist drives every state through the window; local_draft_publication_area is deleted, so no second area exists."}}, {"criterion": "AC2: nothing the publish area could do is lost", "outcome": "pass", "revision": "9668e27cb", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_draft_window|application_local_draft_publication_desktop_public_path|local_draft_publication)$'", "detail": "Push, Stop, Show command with Copy, Check GitHub and Check Again, Create Draft PR, the refused and lost-answer banners, Link to this draft, What is sent and the linked address are each pressed or read; the public path runs them through the window, Git and a scripted GitHub."}}, {"criterion": "AC3: a push from the drawer reads GitHub when it finishes", "outcome": "pass", "revision": "9668e27cb", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_local_draft_publication_desktop_public_path)$'", "detail": "Push is allowed, the commits reach a bare repository, and Create Draft PR is offered with no other press."}}, {"criterion": "AC4: the headline says where the draft stands", "outcome": "pass", "revision": "9668e27cb", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_author_mode|qt_local_draft_window)$'", "detail": "test_the_publish_steps decides not on GitHub, ready, unknown and open already; the window says each."}}, {"criterion": "AC5: one button reads GitHub's branch", "outcome": "pass", "revision": "9668e27cb", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_draft_window)$'", "detail": "Compare with GitHub stands only in a pull request's push row; a local draft's branch row holds one check button."}}, {"criterion": "AC6: a workflow's own publisher and an associated draft are as they were", "outcome": "pass", "revision": "9668e27cb", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_local_draft_window|application_local_draft_workflow_desktop_public_path|application_local_draft_author_desktop_public_path)$'", "detail": "Hand Off Plan stands in the creation's place; an associated draft holds no publish steps."}}, {"criterion": "AC7: the drawer fits, and focus stays in the pressed row", "outcome": "pass", "revision": "9668e27cb", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(qt_drawer_surfaces_fit_scale_(100|125|200)|qt_local_draft_window|qt_local_draft_window_native_look)$'", "detail": "Each state in four themes at 280 and 760; focus is checked after a press that rebuilds the rows. Looked at as macOS draws it, dark and light."}}]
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

## What changed

- `decide_author_checklist` decides each publish step's mark, what it waits
  for and the headline; `local_draft_workflow_area` draws one row per step.
  `local_draft_publication_area` is deleted.
- A push of an unpublished draft is followed to its end, and GitHub is read
  then. A push that stopped is said on its row.
- When GitHub has the worktree's newer commits and the candidate is older,
  the step is Refresh the candidate: one press takes them and reads GitHub.
  Before, it offered a command that pushed the older candidate.

Found and corrected on the way:

- A newer candidate still counted as checked by an earlier one's read.
- "Not created" stayed on screen after Check Again had read GitHub.
- Every presentation switched Author's left drawer to the draft's page and
  back, which dropped keyboard focus.
- The publication banner was measured before its buttons were added, so its
  words were cut until the next layouts.

## Checked before landing

On `9668e27cb`, 796 of the dev preset's tests: the ones over the changed
surfaces, every gate that reads sources, and the quick ones. All pass but
`application_review_tour_publication_stop`, whose diagnostic log now and then
lacks its recovery entry. It fails as often without this change: 1 run in 50
on `ba52bc939` and 1 in 50 here.

## Not run

`live_second_account_course` follows the new controls and builds; it has not
been run against GitHub since.
