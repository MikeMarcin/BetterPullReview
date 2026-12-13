---
schema: "implement-rfc.card.v1"
id: "BPR-2066"
title: "Push, and Create draft PR without leaving the application"
status: "Parked"
rfcs: ["RFC-BPR-0114"]
metadata: {"criteria":["AC03","AC04","AC07","AC08"],"milestone_plan":{"id":"local-draft-authoring-v1","path":"docs/rfcs/plans/local-draft-authoring-v1/milestone-plan.json"},"reopened_choices":["PUBLISH-01"],"reservation":"docs/issues/_reservations/BPR-2062--BPR-2071--3110069c9cbb.json","imported_from":"docs/rfcs/assets/local-draft-authoring-v1/cards/DRAFT-0005-push-and-create-draft-pr-in-one-flow.md"}
depends_on: ["BPR-2065", "BPR-2029"]
parked_on: "human-review"
---

# Push, and Create draft PR without leaving the application

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0114](../../rfcs/RFC-BPR-0114-commit-and-push-a-local-pr-draft-through-the-authors-own-git.md), criteria `AC03`, `AC04`, `AC07`, `AC08`.

Push of the draft's one branch to the resolved hosted repository by its configured URL, create or fast-forward only; the preview; refusals and their reasons; observation of the hosted head and the hand-over to Create draft PR…; Push from a local draft already associated with a pull request; and the reporting form of RFC-BPR-0099. Reconciles RFC-BPR-0111's live text and BPR-2029 under the pack's amendment. Load `frontend-design:frontend-design` before the Qt work.

## Intended verification

A local bare repository as the hosted side covers create, fast-forward, a refused non-fast-forward, a pre-push hook and an isolated local clone whose `origin` is a primary clone. One live course on `MikeMarcin/BPR-Test` pushes a branch through the author's credential helper, observes the head and creates a draft pull request, then closes what it made. The owner's look (AC08) is an attended review on a frozen build.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/local-draft-authoring-v1/IMPLEMENTATION_PROMPT.md).

`PUBLISH-01` was reopened on 2026-11-10; see the [decision record](../../rfcs/assets/local-draft-authoring-v1/DECISIONS.md#decisions) and the [proposed amendment](../../rfcs/assets/local-draft-authoring-v1/AMENDMENTS.md).

## Pulled forward (owner redesign, 2026-11-12)

Delivered on lane `claude/v0-5-0-prerelease-targets-52265d` under the owner's
redesign of local drafts ([accepted design](../../design/local-draft-pr-window-v1/README.md));
the RFC's amendment of 2026-11-12 is authoritative for scope. The
local-draft-authoring milestones must not build this again. Evidence:
[RFC-BPR-0113 ledger](../../verification/RFC-BPR-0113.md),
[RFC-BPR-0114 ledger](../../verification/RFC-BPR-0114.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Needs refreshing: Push was delivered and run live (RFC-BPR-0114 ledger). Still open: Create draft PR after a push (not rerun), the AC06 stop and timeout courses, and AC07 (push from an associated draft).
This is a read-only tracker audit: it changes no status, folder or metadata.

## Status 2026-12-07

The audit above is refreshed: Push and Create Draft PR were delivered on the
v0.5.0 lane and the AC06 stop and timeout courses passed under [[BPR-2065]]
(2026-11-13). This round finished what was still open; evidence in the
[RFC-BPR-0114 ledger](../../verification/RFC-BPR-0114.md#remaining-criteria-2026-12-07-bpr-2066).

| Criterion | State |
|---|---|
| AC03 | Pass. `isolated_clone_push` in `local_changes` (an isolated clone whose `origin` is the primary clone pushes to the hosted repository, its hook runs from the worktree, its configuration and refs unchanged); live course `live-draft-push` on BPR-Test: Push, then Create Draft PR in the window made draft #194 on the pushed head (closed and branch deleted afterwards) |
| AC04 | Pass (2026-11-13): another author's push refuses Push before anything runs; no force operation in the catalogue |
| AC07 | Pass. Same live course: a later commit left `1 ahead of #194` with #194's head unmoved at two checks; Push moved it |
| AC08 | Pending owner. Accepted 2026-11-13: Local Changes with staging, the commit box and push line, the agent's message. Not yet asked: the push line's refused state and the one-time question (two looks, one question each) |

`PUBLISH-01`: amendment A1 is applied to
[RFC-BPR-0111](../../rfcs/RFC-BPR-0111-draft-publication-and-continuity.md)
(the native branch decision and its AC01 now say BPR pushes on the author's
press, with the named push as the fallback), and decision D13 of the v0.5.0
pack carries a successor note. [[BPR-2029]] is done and is not rewritten.

Parked on `human-review` for the two AC08 looks.

## Attended review 2026-12-12

AC08 awaits the owner's decisions in session `87060aa21543d247117bfd661d7df8dc`.
The replacement build supersedes the December 7 launch instructions.
Its state is at
`/Users/jaeger/.attended-review-state/bpr-local-author-20261212.PSGBF7oW/state`.
The frozen source is `c6c156c0254c682790cb40e01e0218c60a3ec1d1`,
the revision of the offscreen renders. Each launch opens a fresh sample
draft using a local remote and the fixture agent. Its launcher checks
passed, and both private HTTPS and loopback served the ready candidates.

The two questions cover the disabled Push action after the remote
advances and the one-time permission question. The launcher reached both
“2 ahead of GitHub” and “GitHub has commits this branch does not”. Open the
branch menu to see the refused action. The desktop course also checked
decline, the fallback commands, unchanged remote, later consent and Push.
