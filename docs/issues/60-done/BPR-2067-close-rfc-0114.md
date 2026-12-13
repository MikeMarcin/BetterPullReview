---
schema: "implement-rfc.card.v1"
id: "BPR-2067"
title: "Verify and close RFC-BPR-0114"
status: "Done"
rfcs: ["RFC-BPR-0114"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08"],"milestone_plan":{"id":"local-draft-authoring-v1","path":"docs/rfcs/plans/local-draft-authoring-v1/milestone-plan.json"},"reopened_choices":["PUBLISH-01"],"reservation":"docs/issues/_reservations/BPR-2062--BPR-2071--3110069c9cbb.json","imported_from":"docs/rfcs/assets/local-draft-authoring-v1/cards/DRAFT-0006-close-commit-and-push.md","draft_title":"Close commit and push through the author's own Git"}
depends_on: ["BPR-2065", "BPR-2066"]
closeout_for: ["RFC-BPR-0114"]
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"43d63eb4360326accfe694b0fb56a53bc4fa1723","evidence":{"kind":"command","detail":"As amended 2026-11-12: Commit N Files makes one commit on the checked-out branch holding exactly the staged content, recorded with the author's Git identity and signing configuration after the repository's commit hooks ran, and every unstaged change is as it was before; Stage Change stages exactly that change. `local_changes` (exact staged content, the pre-commit hook ran, the unstaged file as it was, Stage Change writes one change); `signed_commit` in `local_changes` (2026-12-07: the repository's `commit.gpgsign` and SSH signing program ran and the commit carries the signature under the configured identity); desktop course"}},{"criterion":"AC02","outcome":"pass","revision":"6887928bdfdc12eff957fd7b54ae09e0eeee1be9","evidence":{"kind":"command","detail":"As amended 2026-11-12: Commit runs no Git when nothing is staged, the subject is empty, the head is detached or a path is unmerged; a refusing hook leaves no commit and its output is shown; Amend is refused while the last commit is on GitHub. `core_local_changes` (every refusal); `local_changes` (refusing `commit-msg` hook: no commit, output in the banner; Amend withdrawn once GitHub has the commit)"}},{"criterion":"AC03","outcome":"pass","revision":"43d63eb4360326accfe694b0fb56a53bc4fa1723","evidence":{"kind":"command","detail":"`local_changes` and the desktop course (local bare \"hosted\" repository, no upstream or tracking ref written, the worktree's own `insteadOf` applies); `isolated_clone_push` in `local_changes` (2026-12-07: an isolated clone whose `origin` is the primary clone pushes to the hosted repository, the pre-push hook runs from the isolated worktree, its configuration and refs unchanged); live 2026-12-07 on BPR-Test (`live-draft-push`): Push through the owner's credential helper, `Up to date with GitHub`, then Create Draft PR in the window made draft #194 on the pushed head ([ledger](../../verification/RFC-BPR-0114.md#remaining-criteria-2026-12-07-bpr-2066))"}},{"criterion":"AC04","outcome":"pass","revision":"6887928bdfdc12eff957fd7b54ae09e0eeee1be9","evidence":{"kind":"command","detail":"`local_changes` and desktop course (another author's push: refused before anything runs, banner, hosted branch unchanged); `architecture_boundaries` rule with its negative control"}},{"criterion":"AC05","outcome":"pass","revision":"6887928bdfdc12eff957fd7b54ae09e0eeee1be9","evidence":{"kind":"command","detail":"`local_changes` (asks once, remembered for the draft; declined runs nothing and shows the commands)"}},{"criterion":"AC06","outcome":"pass","revision":"6887928bdfdc12eff957fd7b54ae09e0eeee1be9","evidence":{"kind":"command","detail":"`local_changes` `stopped_and_timed_out_pushes`; `application_dependable_session_public_path` step 2b; `GIT_TERMINAL_PROMPT=0`"}},{"criterion":"AC07","outcome":"pass","revision":"43d63eb4360326accfe694b0fb56a53bc4fa1723","evidence":{"kind":"command","detail":"Live 2026-12-07 on BPR-Test (`live-draft-push`): after #194 was created from the draft, a later commit `8dcedac4c2fc` left the line `1 ahead of #194` with #194's head unmoved at two checks; Push moved #194's head to it ([ledger](../../verification/RFC-BPR-0114.md#remaining-criteria-2026-12-07-bpr-2066))"}},{"criterion":"AC08","outcome":"pass","revision":"c6c156c0254c682790cb40e01e0218c60a3ec1d1","evidence":{"kind":"observation","detail":"Owner accepted local-git-consent, push-refused on the frozen build in session 87060aa21543d247117bfd661d7df8dc. See BPR-2066 for decision IDs. Earlier editor and Local Changes decisions are recorded in session 767b92339e278ea303b3836f21426fd3."}}]
---

# BPR-2067: Verify and close RFC-BPR-0114

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0114](../../rfcs/RFC-BPR-0114-commit-and-push-a-local-pr-draft-through-the-authors-own-git.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`.

Acceptance assessment for commit and push from a local draft, and for the reconciled PUBLISH-01 text.

## Intended verification

Judge every criterion on the composed application, state the platforms the runner is qualified on, and confirm the amendment's before-and-after text is applied to the live RFCs it names.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/local-draft-authoring-v1/IMPLEMENTATION_PROMPT.md).

`PUBLISH-01` was reopened on 2026-11-10; see the [decision record](../../rfcs/assets/local-draft-authoring-v1/DECISIONS.md#decisions) and the [proposed amendment](../../rfcs/assets/local-draft-authoring-v1/AMENDMENTS.md).

## Closeout checklist

RFC base: `b0d54697a6db6b17b459a751515de60aff14d65d`.

Criteria as amended by
the owner on 2026-11-12 (the RFC's amendment gives AC01, AC02 and AC08 new
text; the others stand). Refreshed 2026-12-07 from the
[RFC-BPR-0114 ledger](../../verification/RFC-BPR-0114.md); the runner is
qualified on macOS and Linux (POSIX); on Windows the author's Git answers
`unavailable` and the courses skip after Check Again.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** With selected uncommitted files, Commit… makes one commit on the draft's branch holding exactly those files' captured content, recorded with the author's Git identity and signing configuration and after the repository's commit hooks ran, and every other staged or unstaged change is as it was before. | As amended 2026-11-12: Commit N Files makes one commit on the checked-out branch holding exactly the staged content, recorded with the author's Git identity and signing configuration after the repository's commit hooks ran, and every unstaged change is as it was before; Stage Change stages exactly that change. `local_changes` (exact staged content, the pre-commit hook ran, the unstaged file as it was, Stage Change writes one change); `signed_commit` in `local_changes` (2026-12-07: the repository's `commit.gpgsign` and SSH signing program ran and the commit carries the signature under the configured identity); desktop course | Pass | `6887928bd`; signing: `43d63eb43` |
| **AC02:** Commit… runs no Git when the branch, head or a selected file differs from the candidate. A refusing hook leaves no commit and its output is shown. A hook that changes content leaves a commit BPR reports as differing from the candidate, with the refresh offered. | As amended 2026-11-12: Commit runs no Git when nothing is staged, the subject is empty, the head is detached or a path is unmerged; a refusing hook leaves no commit and its output is shown; Amend is refused while the last commit is on GitHub. `core_local_changes` (every refusal); `local_changes` (refusing `commit-msg` hook: no commit, output in the banner; Amend withdrawn once GitHub has the commit) | Pass | `6887928bd` |
| **AC03:** Push sends the draft's branch to the resolved hosted repository, including from an isolated local clone whose `origin` is the primary clone, runs the pre-push hooks from the worktree, authenticates through the author's own credential helper, and leaves the clone's configuration and branches unchanged; BPR then observes the hosted head and Create draft PR… proceeds without the author leaving the application. | `local_changes` and the desktop course (local bare "hosted" repository, no upstream or tracking ref written, the worktree's own `insteadOf` applies); `isolated_clone_push` in `local_changes` (2026-12-07: an isolated clone whose `origin` is the primary clone pushes to the hosted repository, the pre-push hook runs from the isolated worktree, its configuration and refs unchanged); live 2026-12-07 on BPR-Test (`live-draft-push`): Push through the owner's credential helper, `Up to date with GitHub`, then Create Draft PR in the window made draft #194 on the pushed head ([ledger](../../verification/RFC-BPR-0114.md#remaining-criteria-2026-12-07-bpr-2066)) | Pass | `6887928bd`; isolated clone and live course: `43d63eb43` |
| **AC04:** A push that is not a fast-forward is refused and reported with its reason, and BPR's own-Git operation catalogue holds no force, delete, tag, reset, stash or checkout operation. | `local_changes` and desktop course (another author's push: refused before anything runs, banner, hosted branch unchanged); `architecture_boundaries` rule with its negative control | Pass | `6887928bd` |
| **AC05:** The first Commit or Push in a local draft asks the hooks-and-configuration question once. Declining runs nothing and shows the exact commands. The isolated runner still runs with no hooks, credential helper, protocol or system configuration. | `local_changes` (asks once, remembered for the draft; declined runs nothing and shows the commands) | Pass; the question's wording is part of AC08's look | `6887928bd` |
| **AC06:** An operation that needs typed input fails within its bounded wait with that reason. After a cancellation or a lost answer BPR observes the result and repeats nothing. A review submission elsewhere completes while a push is in flight. | `local_changes` `stopped_and_timed_out_pushes`; `application_dependable_session_public_path` step 2b; `GIT_TERMINAL_PROMPT=0` | Pass | `6887928bd` |
| **AC07:** From a local draft associated with a pull request, later commits reach the pull request's branch only on the author's Push. | Live 2026-12-07 on BPR-Test (`live-draft-push`): after #194 was created from the draft, a later commit `8dcedac4c2fc` left the line `1 ahead of #194` with #194's head unmoved at two checks; Push moved #194's head to it ([ledger](../../verification/RFC-BPR-0114.md#remaining-criteria-2026-12-07-bpr-2066)) | Pass | `43d63eb43` |
| **AC08:** On a frozen build, the owner accepts the Commit… and Push previews, the one-time question and a failed-hook banner. | As amended 2026-11-12: On a frozen build, the owner accepts Local Changes with staging, the commit box with the agent's message, the push line and its refused state, and the one-time question. Accepted 2026-11-13 (session `767b9233…`): `local-changes-commit-push` (Local Changes, staging, the commit box, the push line) and `agent-commit-message`. On December 13 the owner accepted local-git-consent, push-refused in [[BPR-2066]]. | Pass | `c6c156c02` |

## Pulled forward (owner redesign, 2026-11-12)

Delivered on lane `claude/v0-5-0-prerelease-targets-52265d` under the owner's
redesign of local drafts ([accepted design](../../design/local-draft-pr-window-v1/README.md));
the RFC's amendment of 2026-11-12 is authoritative for scope. The
local-draft-authoring milestones must not build this again. Evidence:
[RFC-BPR-0113 ledger](../../verification/RFC-BPR-0113.md),
[RFC-BPR-0114 ledger](../../verification/RFC-BPR-0114.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Needs refreshing: the checklist reads 'Not implemented' throughout, but the RFC-BPR-0114 ledger records AC01-AC05 as passed and AC06 and AC07 as partly met.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Verification on 2026-12-13

The amended criteria AC01–AC08 pass. I verified the author press and fallback command in RFC-BPR-0111, including its amended AC01. The original runner qualification covers macOS and Linux. Windows now runs the author’s Git and passed the automated checks recorded in the ledger. The native-window and credential checks on [[BPR-2603]] remain open. This closeout gives those checks no credit.
