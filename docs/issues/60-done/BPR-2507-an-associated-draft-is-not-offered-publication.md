---
schema: "implement-rfc.card.v1"
id: "BPR-2507"
title: "A pull request opened into a local worktree is on GitHub in Author's publication area too: an associated draft is not offered Not on GitHub, the push command, Check Again or Create draft pull request"
status: "Done"
rfcs: ["RFC-BPR-0111"]
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2507--BPR-2508--416293c8a5e9.json","kind":"defect","found_by":"owner, 2026-12-04, Author's Workflow drawer after setting up a local worktree for a draft pull request read from GitHub: the checklist said the draft pull request is on GitHub and the panel under it said Not on GitHub and offered to create it","related_cards":["BPR-2460","BPR-2105","BPR-2508"],"related_rfcs":["RFC-BPR-0111","RFC-BPR-0122"],"frontend_design":"frontend-design:frontend-design loaded before the Qt change; the change removes a wrong panel and names the pull request by number, no new visual language","owner_step":"waived by the owner, 2026-12-04 (coordinator relay): the Enterprise Server and github.com looks in the Owner step below are not asked","refusing_gate":"reasoned from the sources, not observed: admitted_publication_server, so the host was an Enterprise Server. A tests-on build hands the publisher no account at all unless started with designated live publication (window_construction.cpp, set_publishing), which reads as no account, not unsupported_host; a tests-off build admits only the github.com server contract. After this change neither gate is reached for an associated draft"}
acceptance: [{"criterion": "AC1: after setting up or choosing a worktree for a pull request read from GitHub, on github.com or an Enterprise Server host, the Workflow drawer names it on GitHub by number and nowhere says Not on GitHub or offers to push or create it", "outcome": "pass", "revision": "lane worktree-agent-a05cd80f94bce5429 over main c6a3f90a4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_author_mode|qt_local_draft_window|application_author_worktree_public_path)$'", "detail": "core_author_mode test_a_draft_on_github: a draft associated with #41 on ghe.example.com is on GitHub by number, drafted, not Publishable, its pull-request row observed and no create or branch row, in the draft_pull_request and open_pull_request cases. qt_local_draft_window an_associated_draft_is_on_github: the window on a draft associated with #41 on ghe.example.test, in Author: headline 'Draft pull request #41', 'The draft pull request is on GitHub' shown, the publication area hidden, and the Workflow page's visible words hold none of 'Not on GitHub', 'Create draft pull request', 'Check GitHub', 'Check Again', 'What is sent', 'git push' or 'cannot create pull requests'; the same with a publication plan recorded before the association. application_author_worktree_public_path: after Set Up Worktree on the pack-backed github.com fixture the probe reports publish-steps=on-github, which now also fails when the publication area is shown or Create draft pull request is offered. The set-up stage has no Enterprise Server twin; the host plays no part in the rule (core::draft_on_github reads the association, not its host)."}}, {"criterion": "AC2: opening that drawer runs no publication check, and no 'cannot create pull requests on this host' line appears", "outcome": "pass", "revision": "lane worktree-agent-a05cd80f94bce5429 over main c6a3f90a4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(application_author_worktree_public_path|application_local_draft_publication_desktop_public_path)$'", "detail": "local_draft_desktop::open_publication starts no check for a draft on GitHub, and local_draft_workbench::check_publication returns before any provider call for one, so neither admitted_publication_server nor designated_pull_request_account is reached. The public path's set-up probe reports checked=0 (Publishing neither Checked nor Checking) and the stage requires it. application_local_draft_publication_desktop_public_path (an unpublished draft is checked and published) still passes. Which gate refused the owner's check was not observed; the sources say admitted_publication_server (an Enterprise Server host), since a tests-on build without designated live publication gives the publisher no account."}}, {"criterion": "AC3: an unpublished local draft, and one BetterPullReview published, look as they do today", "outcome": "pass", "revision": "lane worktree-agent-a05cd80f94bce5429 over main c6a3f90a4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(core_author_mode|qt_local_draft_window|qt_drawer_surfaces_fit_scale_(100|125|200)|qt_workbench_window_scale_100|application_local_draft_(desktop|author_desktop|publication_desktop|workflow_desktop)_public_path)$'", "detail": "core: a plain draft is Publishable with no number; a linked publication (#52, a draft) is on GitHub by number and keeps its linked view (Publishable); linked and associated keeps the linked view. qt_local_draft_window: an unpublished local draft still shows the publication area and 'Not on GitHub'. The local draft courses and the drawer fit course at 100, 125 and 200 pass unchanged."}}, {"criterion": "AC4: the tests above, core-only, architecture_boundaries and the documentation gate", "outcome": "pass", "revision": "lane worktree-agent-a05cd80f94bce5429 over main c6a3f90a4", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^(architecture_boundaries|architecture_boundary_contract|core_dependency_boundary|core_boundary_contract|core_computation_boundaries|application_review_round_trip_composition_contract)$'; cmake --preset core-only && cmake --build --preset core-only && ctest --preset core-only -R '^(core_author_mode|architecture_boundaries|core_dependency_boundary|core_boundary_contract)$'; _coding-standard/scripts/format.py; _coding-standard/scripts/tidy.py --build-dir build/dev --warnings-as-errors; python3 scripts/verify_documentation.py --root .", "detail": "All pass. application_review_round_trip_composition_contract is resealed for the production application manifest (0a293c0130ca...: local_draft_desktop.cpp's guard and main.cpp's tests-on probe); source inventory, full-application and mutation digests unchanged. core-only: the preset configures and builds whole; core_author_mode, architecture_boundaries, core_dependency_boundary, core_boundary_contract, core_computation_boundaries and core_local_changes pass there. format.py is clean on every changed C++ file (clang-format 22.1.8); tidy.py --warnings-as-errors passes on the 11 changed src units. verify_documentation.py (run with the MASK implement-rfc scripts on PYTHONPATH, which the lane lacks) refuses only the placeholder ids BPR-2507 and BPR-2508, which the owner renumbers on main."}}]
---

# BPR-2507: A pull request opened into a local worktree is on GitHub in the publication area too

After the author sets up or chooses a local worktree for a pull request
read from GitHub ([[BPR-2460]]), Author's Workflow drawer contradicted
itself. The checklist said the pull request is on GitHub. The publication
area right under it said it is not and offered to create it:

```text
On GitHub
  ✓ The draft pull request is on GitHub
    Seen on GitHub

  [No workflow ⇅]  None is set up. Changes, Description and Tour need none.

Not on GitHub
This connection cannot create pull requests on this host.

Create draft pull request
  ○ Push <branch>
  ○ Create the draft pull request
  [git push … <branch>]
  [Copy] [Check Again]

What is sent
  From       <owner>/<repo> <branch>
  Into       <owner>/<repo> <base>
  Version    Candidate 1, …
  Title      …
  Kept here  Local comments and conversations
```

Nothing should be published here. The pull request already exists, and the
draft is already associated with it.

## Observed

The owner, 2026-12-04, on a draft pull request in a repository that is not
the designated live test repository (its host, github.com or an Enterprise
Server, was not recorded). They opened it from GitHub, set up a local worktree
for it from Author's worktree row, and opened the Workflow drawer. The
upper half was right. The lower half was the publication area for a local
draft that was never published, plus the failure from a GitHub check.

## Cause (line references verified on c6a3f90a4)

### Two answers to "is it on GitHub"

Setting up or choosing the worktree creates or resumes the branch's local
draft and *associates* it with the pull request (`core::associate_draft`,
called from `src/application/src/author_worktree.cpp`). The draft then has
`Association` set and no `Publication` journal, because BetterPullReview did
not create the pull request.

- The checklist counted the association as being on GitHub: `linked(draft)`
  in `src/core/src/author_mode.cpp` (line 10) was
  `Association.has_value() || Publication->Journal.Phase == linked`.
- The publication area counted only its own journal:
  `local_draft_publication_area::present`
  (`src/adapters/qt/src/local_draft_publication_area.cpp`, line 348) read
  `linked` as `Journal.Phase == linked`, so with no journal it showed "Not
  on GitHub", the push command, Copy, Check GitHub/Check Again, the create
  steps and "What is sent". `local_publication_state_text` (line 133) read
  only `Journal.Link` too.
- The Workflow area's own `linked` (`local_draft_workflow_area.cpp`, line
  544) was the same journal-only test.
- A third copy of the rule, `local_linked` in
  `workbench_window_author_mode.cpp` (line 70), decides Author's case.

### Why the area was shown at all

[[BPR-2460]] hid the publication area only when no draft backs the
checklist (`local_draft_parts.cpp`, line 854:
`PublicationArea->setVisible(aAuthorMode.Checklist.Drafted)`). With a
worktree set up there is a draft, so the area came back.

### Where the failure line came from

`local_draft_desktop::open_publication` (`src/app/src/local_draft_desktop.cpp`,
line 823) runs `Host->check_publication`, and the area's own Check GitHub
button does too. The provider refused before sending anything with
`github_publication_failure::unsupported_host`, which
`publication_failure_words` (`src/application/src/local_draft_workbench.cpp`,
line 23) words as "This connection cannot create pull requests on this
host." Two gates can refuse it: `admitted_publication_server`
(`src/adapters/github/src/github_publication_contract.cpp`, line 453) for
any Enterprise Server host, and in a tests-on build
`designated_pull_request_account`
(`src/app/src/github_application/review_mutation_selection.cpp`, line 268,
not 258) for any repository but the designated test repository. Which one
refused the owner's check was not observed (the host was not recorded),
but the sources settle it: a tests-on build hands the publisher no account
unless it was started with designated live publication
(`window_construction.cpp`, `set_publishing`), and no account reads as
signed out, not `unsupported_host`. So the refusal came from
`admitted_publication_server`, and the owner's host was an Enterprise
Server. After this change neither gate is reached for an associated draft.

## What changed

### 1. One rule for "this draft is on GitHub"

`src/core/include/bpr/core/local_draft_publication.hpp` adds
`core::draft_on_github` (an association, or a linked publication),
`core::draft_pull_request_number` (the association's number, else the
link's) and `core::draft_associated_only` (on GitHub by association alone).
`decide_author_checklist` uses them, and its checklist gains `Publishable`:
a draft backs it and is not on GitHub by association alone. The
publication area, `local_publication_state_text`, the Workflow area's
headline and publisher buttons, and the window's `local_linked` all read
the core rule instead of the journal. The Workflow area keeps the journal
test only for the follow-up's Hand Off, which the core's
`hand_off_follow_up` refuses without a linked journal.

### 2. An associated draft is not offered publication

- `local_draft_parts::present_author_mode` shows the publication area only
  when `Checklist.Publishable`. A draft with a linked journal keeps today's
  linked view.
- An associated draft runs no publication check:
  `local_draft_desktop::open_publication` does not start it, and
  `local_draft_workbench::check_publication` returns before asking any
  provider when the draft is on GitHub. No `unsupported_host` line can
  appear for a pull request that already exists.
- The headline names the pull request by number: "Draft pull request #N"
  (Author's case for an associated local draft is a draft pull request, as
  before). If the area is ever drawn for such a draft it says "Pull request
  #N" and "Pull request #N is on GitHub, opened here from GitHub."; a linked
  publication whose link is no longer a draft says "Pull request #N".

### 3. Not done as the card wrote it

- The Qt course is `qt_local_draft_window` (`an_associated_draft_is_on_github`,
  `tests/adapters_qt/local_draft_window_tests.cpp`), not
  `qt_workbench_window`: it drives the same `workbench_window` through
  `present_local_draft` and `present_local_changes`, and builds far faster.
- An associated local draft whose pull request is open (not a draft) is not
  reachable in the window: `author_case` passes no draft fact for a local
  draft, so the case is always `draft_pull_request`. The open case is held
  in the core course (`test_a_draft_on_github` runs both cases).
- `application_author_worktree_public_path` judges the set-up stage on the
  pack-backed github.com fixture only; that stage has no Enterprise Server
  twin (the GHES fixture stage reads the pull request with no worktree, as
  [[BPR-2460]] AC5 already holds). The stage's probe line now also fails
  when the publication area is shown or offers Create draft pull request,
  and carries `checked=0` (no publication check started or done). It does
  not count `find_pull_requests` calls; the guard in
  `local_draft_workbench::check_publication` stops the check before any
  provider call.

## Acceptance

- AC1. After setting up or choosing a worktree for a pull request read from
  GitHub, on github.com or an Enterprise Server host, Author's Workflow
  drawer says the pull request is on GitHub by number, and nowhere says
  "Not on GitHub" or offers to push or create it.
- AC2. Opening that drawer runs no publication check, and no "cannot create
  pull requests on this host" line appears.
- AC3. An unpublished local draft, and one BetterPullReview published, look
  as they do today.
- AC4. The tests above, `core-only`, `architecture_boundaries`, and
  `python3 scripts/verify_documentation.py --root .` pass.

## Owner step (waived)

Waived by the owner on 2026-12-04 (relayed by the coordinator): "On a draft
pull request on an Enterprise Server host that you opened from GitHub, set
up a worktree from Author's worktree row and open the Workflow drawer. It
says "Draft pull request #N" with the on-GitHub row, and has no Not on GitHub
panel or Check Again under it. Do the same on a github.com pull request."

## Out of scope

- Admitting Enterprise Server hosts for creating pull requests
  (`admitted_publication_server`).
- The workflow picker's "None is set up" line beside the checklist.
- Address feedback and the Feedback area ([[BPR-2105]]).
- The Changes tab's own push corner, which the owner found on the same
  window: [[BPR-2508]].
