---
schema: "implement-rfc.card.v1"
id: "BPR-2101"
title: "Agent workspaces and scratch folders: disk use in Insights, cleanup in Settings and by pull request state"
status: "Done"
rfcs: ["RFC-BPR-0096", "RFC-BPR-0104"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2101--BPR-2101--44805dfe5f1b.json","origin":"owner look e97c6a3d (RFC-BPR-0104-AC03-bound, Reject), 2026-11-11","related_cards":["BPR-2007"],"milestone_plan":{"id":"bpr-2101-agent-disk-use","path":"docs/rfcs/plans/bpr-2101-agent-disk-use/milestone-plan.json"}}
depends_on: []
acceptance: [{"criterion":"1","outcome":"pass","revision":"0649811fd0e0f8bc5d5b45ee20c1d788172bf160","evidence":{"kind":"command","detail":"qt_insights_agents_section, application_insights_public_path and sqlite_insights_storage verified measured categories and budgets. The light, dark and minimum views retain exact amounts."}},{"criterion":"2","outcome":"pass","revision":"fa10248f25c750b44c83281f7836253bf9292db1","evidence":{"kind":"command","detail":"The Settings and Git ownership checks cover inactive generations, hidden edits and unverifiable content. The three cleanup choices are unique and off by default."}},{"criterion":"3","outcome":"pass","revision":"be7aea4bc6bcc68877d681dbaeedc3344ae2761e","evidence":{"kind":"command","detail":"The queue, GitHub reads and native session courses verify departure, lost continuation, retained transcript and restart between the workspace and scratch cleanup."}},{"criterion":"4","outcome":"pass","revision":"be7aea4bc6bcc68877d681dbaeedc3344ae2761e","evidence":{"kind":"command","detail":"The Git ownership and expiry and session storage courses exercise inactive reclamation and active protection. Turn admission waits for cleanup."}},{"criterion":"5","outcome":"pass","revision":"2092ff1f4349d5394a6a3affd835e89dcf614708","evidence":{"kind":"observation","detail":"The owner accepted storage-rows on the revised frozen build in session 5c54016c917eb50098a2852a42518985. The earlier acceptances and both rounds of decision IDs are recorded on this card."}}]
---

# Agent workspaces and scratch folders: disk use in Insights, cleanup in Settings and by pull request state

## Origin

The owner, rejecting the turn-start scratch bound in session `e97c6a3d`
(2026-11-11): "This needs to be a configurable setting. We also need to make
sure that we clean up scratch folders somehow, maybe once the PR is approved
or removed from the list or just over time. I'm not entirely sure but we need
to make sure that our app doesn't just consume disk space without bounds. And
we should be able to see disk space usage from workspaces and scratch folders
in insights and settings should give options to clean up too."

## What BPR-2007's post-review round already does

The scratch folder's limit is a setting (256 MiB to begin with) and a turn
that passes it is stopped; scratch folders unused for a set number of days
(30 to begin with) are removed at startup; Settings › Agents & context shows
what the scratch folders hold and has Clear scratch folders. See
[RFC-BPR-0104](../../rfcs/RFC-BPR-0104-agent-scratch-folder-and-opt-in-builds.md).

## Scope and acceptance

1. Insights shows the disk used by agent workspaces (the disposable checkouts
   RFC-BPR-0096 retains with native conversations) and by scratch folders,
   measured off the decision lane with a bounded walk, and says when a
   measure was cut short.
2. Settings › Agents & context shows the retained workspaces' total and
   offers to remove those of inactive conversations (all, or unused for N
   days), using RFC-BPR-0096's exact owned-path cleanup; active work, pending
   proposal provenance and modified or unverifiable contents are protected
   and reported as kept.
3. A pull request merged, closed, or removed from the reviewer's list has its
   agents' scratch folders and retained workspaces removed (the
   conversation's transcript stays readable; native resumption becomes
   unavailable, as RFC-BPR-0096 says of workspace loss). Which states clean
   up is a setting.
4. Nothing grows without a bound: the retained workspaces have a total limit
   (a setting) past which the oldest inactive generation is reclaimed, as
   RFC-BPR-0096's "bounded storage policy" asks, with the thresholds recorded.
5. Owner look on a frozen build: Insights' disk section and the Settings
   cleanup rows, Accept or Reject each.

Load frontend-design before the Qt work. RFC-BPR-0096's owner large-project
amendment ("No automatic deletion or larger replacement cap is introduced")
is amended by this card's acceptance: the owner asked for bounded disk use.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Not built: Insights shows only store sizes (insights_window.cpp:559-564), with no row for workspaces or scratch folders, and there is no cleanup by pull request state.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Progress 2026-12-07 (stopped at the owner's request)

- Item 1, built: Insights › Storage has rows for Agent workspaces (the
  RFC-BPR-0096 neighbourhood) and Agent scratch folders (the RFC-BPR-0104
  root, now chosen by `agent_scratch_root` for both the agents and
  Insights), measured on the Insights lane with a walk that follows no link
  and stops after 262,144 entries; a walk cut short reads "At least …,
  measure cut short" and the total "at least". Evidence:
  `sqlite_insights_agents_storage` (sum, link ignored, cut short at a bound,
  missing folder empty, rows and total in `measure()`),
  `qt_insights_agents_section` (row text, cut-short wording, total),
  `application_insights_public_path` (the composed app's rows, the fixture's
  two 3 MiB scratch folders measured whole).
- Items 2 and 4: delivered by [[BPR-2293]] (`766f94c64`): Settings' retained
  workspaces row with Remove, the KeepDays (7) and CapGb (20) policy, oldest
  first, in-use kept and reported.
- Item 3, not built: cleanup by pull request state. The seam is the queue's
  `enrollment_departure` (closed, removed_by_reviewer), but a departure names
  host/owner/repo/number while retained workspace keys and native session
  scopes carry the epoch catalog's repository and pull request IDs; a lookup
  from the ref to those IDs (or recording the ref beside the key) is needed,
  plus the setting naming which states clean up. Worth its own card; this
  lane could not allocate one (only the main integrator may reserve IDs).
- Item 5, not prepared: the owner look (Insights' disk rows, the Settings
  rows) on a frozen build of the `insights-budget-v1` fixture.

## Review candidate 2026-12-12

Items 1 to 4 are implemented. The three departure options start off in
Settings › Agents & context. The profile remembers a Home row’s verified
authority at an authenticated read. After a durable departure, it checks
the saved choice, membership and exact ownership on the expiry worker.
A missing row in a search cannot authorize removal. If GitHub supplied
only a closed state, both closure options must be selected. Unknown or
ambiguous ownership keeps the files.

A pending turn, a live turn in another window or an open tour proposal
protects its workspace. Git checks the exact tree for a changed head,
saved branches, tags or stashes, skipped index entries, tracked edits,
untracked and ignored files. A failed check keeps the workspace and
its scratch folders. The session store retires native continuation in
the same transaction that forgets a departed workspace. The transcript
stays readable. Settings keeps its separate age and capacity controls.
See the [limits and behavior](../../ux/insights.md) and
[ownership checks](../../architecture/system-architecture.md).

Verification on macOS used fixture agents and disposable Git repositories.
The 19 focused tests passed, including the Git ownership and expiry course,
session storage and migration, native sessions, review queue enrollment,
GitHub reads, Settings, Insights, profile reset and the architecture and
composition checks. The additional hidden-edit regression failed before
the index check. It passed afterward with the composed Insights, Settings
and architecture checks. The scratch test also reproduced and then cleared
the false failure on a missing scratch root. The storage test covers a
restart between workspace and scratch cleanup with SQLite triggers off.

Item 5 still needs two owner decisions on the frozen build.

### Turn admission during cleanup

After the first 19 checks, a broader run passed 10 of 11. Opening a
different saved chat can start an expiry pass. While it was checking the
old tree with Git, a new question sometimes reported a competing agent.
`application_agent_invocation_native_pinned_contract` reproduced this in
the revision-conflict case on two runs. A send worker now waits for
cleanup on its initial key before reading the session. Stop cancels that
wait. Another active agent still refuses immediately, and cleanup never
waits for another lease.

The eight follow-up checks passed, including that conflict path, actual
competing turns, cancellation, storage and profile reset. Three consecutive
replays of the conflict course passed. The wider run also passed the
Git process, isolation and workspace ownership tests.

## Awaiting owner review 2026-12-12

Item 5 has two separate questions, `storage-rows` and `cleanup-choices`.
Session `4104dc453259b804f86309c2fe118f5f` is ready for decisions.
The state directory is
`/Users/jaeger/.attended-review-state/bpr-insights-20261212.SoahsVEB/state`.
The frozen build uses `57b43de4f30d1eb48eab340ce2b7e8268604b560` and
`insights-budget-v1`. The launcher opened the sample pull request offscreen
with the fixture agent. The later change to turn admission leaves these
views unchanged. The composed Insights test measured 6 MiB in the two
scratch folders and verified the seeded counts and unreported costs.
Qt and public-path tests passed. Both private HTTPS and loopback served
the ready questions. No owner answer is assumed.

## Owner review on 2026-12-13

Session `4104dc453259b804f86309c2fe118f5f` returned through event 25.
The reviewed revision was `57b43de4f30d1eb48eab340ce2b7e8268604b560`.

- Accepted `cleanup-choices` (`ec00ebf3-8d88-4a53-a142-afea35066500`).
- Rejected `storage-rows` (`32d8e621-74c8-4217-aab4-ba4ae68815ed`).

The cleanup decision stands. For Storage the owner wanted a visual
breakdown like the example from AllTheThings. The new ring beside the
table shows workspace, scratch, Git cache and other bytes, with amounts
and shares in anchored tooltips. The detailed rows retain their budgets.
The total and the four amounts are also available as accessible text.

I checked the composed light and dark views with 6 MiB of scratch data
and the minimum-size view. The first boundary run rejected an unanchored
tooltip. With the shared anchored tooltip helper, the macOS dev checks
`qt_insights_agents_section`, `application_insights_public_path`,
`sqlite_insights_storage` and `architecture_boundaries` passed. Item 5
was reopened for the revised Storage view.

## Follow-up on 2026-12-13

The owner’s earlier acceptances stand. The revised question is
`storage-rows` in session `5c54016c917eb50098a2852a42518985`
at `/Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/returned/state`.
All six questions were ready and protected at event 18.
The launcher’s offscreen check passed at `2092ff1f4349d5394a6a3affd835e89dcf614708`.
This is a Fixture agent build. No installed agent ran.

`python3 /Users/jaeger/.attended-review-state/bpr-returned-20261213.LxjmGSQz/changes-v003.i0c3156l/launch-insights-budget-v1.py`

## Revised decisions on 2026-12-13

Session `5c54016c917eb50098a2852a42518985` returned through event 31.
The reviewed revision was `2092ff1f4349d5394a6a3affd835e89dcf614708`.

- Accepted `storage-rows` (`232dc4f7-935f-46cb-9b16-819c2401a7c3`).

The handback at event 31 matches the frozen revision and each candidate fingerprint. The session ended and released the reviewed files at event 32.
