---
schema: "implement-rfc.card.v1"
id: "BPR-2068"
title: "The worktree grant, change runs, and Keep and Revert"
status: "Done"
rfcs: ["RFC-BPR-0115"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC11"],"milestone_plan":{"id":"local-draft-authoring-v1","path":"docs/rfcs/plans/local-draft-authoring-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2062--BPR-2071--3110069c9cbb.json","imported_from":"docs/rfcs/assets/local-draft-authoring-v1/cards/DRAFT-0007-worktree-grant-change-runs-keep-and-revert.md"}
depends_on: ["BPR-2062", "BPR-2007", "BPR-2026"]
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"e3d52eed9203a8b08df11531dd064206430493d5","evidence":{"kind":"command","detail":"Ask for a change... starts a change run in the worktree after the one-time grant question; declining starts nothing; the grant toggle reads Edits this worktree; a chat without a local draft's change dispatch offers neither control; a launch without the grant carries no write rule or profile. Fix on a note and on a finding card are BPR-2069's","command":"ctest --preset dev -R '^(local_draft_change_run|qt_local_change_card|application_agent_launch_policy)$'"}},{"criterion":"AC02","outcome":"pass","revision":"e3d52eed9203a8b08df11531dd064206430493d5","evidence":{"kind":"command","detail":"While a run runs Save, Commit and Push are held with the reason and Save writes nothing; a second change run is refused with the reason; the change host makes no candidate","command":"ctest --preset dev -R '^(local_draft_change_run|core_local_draft_change_run)$'"}},{"criterion":"AC03","outcome":"pass","revision":"e3d52eed9203a8b08df11531dd064206430493d5","evidence":{"kind":"command","detail":"Real repository: edited, created and deleted files listed and nothing else; Keep; Revert restores recorded bytes, removes a created file, restores a deleted one, refuses a file changed since the run and writes nothing","command":"ctest --preset dev -R '^(local_draft_change_run|core_local_draft_change_run|qt_local_change_card)$'"}},{"criterion":"AC04","outcome":"pass","revision":"e3d52eed9203a8b08df11531dd064206430493d5","evidence":{"kind":"command","detail":"Real repository: a commit, branch -f other and tag v9 during a run are reported as the moved head, Branch other and Tag v9","command":"ctest --preset dev -R '^(local_draft_change_run|core_local_draft_change_run)$'"}},{"criterion":"AC11","outcome":"pass","revision":"e3d52eed9203a8b08df11531dd064206430493d5","evidence":{"kind":"command","detail":"Existing launch, tour and hook rows unchanged and passing; Ask for a change... is the only change-run control wearing the agent accent; the side chat fits at 300, 340 and 420 at 100, 125 and 200 percent","command":"ctest --preset dev -R '^(application_agent_launch|application_agent_launch_policy|application_agent_invocation_host|core_local_draft_tour|qt_local_change_card|qt_tour_side_chat_width_scale_.*)$'"}}]
---

# The worktree grant, change runs, and Keep and Revert

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0115](../../rfcs/RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC11`.

The change-run kind and its Changes session bound to the worktree; the Edits this worktree grant, its question, memory and withdrawal; Ask for a change…; the recorded state before a run; the run's changes with Keep and Revert through the write port; the report of a moved head or other changed branch or tag; and the exclusions while a run is active. Reconciles RFC-BPR-0104's live text under the pack's amendment.

## Intended verification

A fixture agent that edits, creates and deletes files, one that moves the head and one that moves another branch, against real temporary worktrees. Launch-argument tests show the grant passed for a local draft and never for a pull request review. Tour runs and one-shot hooks keep their existing read-only tests.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/local-draft-authoring-v1/IMPLEMENTATION_PROMPT.md).

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. RFC-BPR-0115 is not built: agent_grant.hpp:65 says the change run's 'Edits this worktree' level comes 'later'. RFC-BPR-0115 already marks its RFC-BPR-0109 evidence mentions void.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Implementation record

Implementation commit `e3d52eed9`. Frontend-design guidance was loaded before
the Qt work.

- **Core** (`local_draft_change_run.hpp/.cpp`): the change-run kinds, the
  Changes session thread `changes` (bound to the worktree, not a candidate),
  the grant's words and question (with the building sentence when Build and
  run tests is on), the refusals before a run (another branch, unsaved edits,
  a run or question open, a refresh pending), the record of branch, head,
  refs and the bytes of every uncommitted file within the bounds, the
  uncaptured question, the comparison after the run, Revert's plan and its
  refusals, the report of a moved head and of each other branch or tag
  created, moved or removed, and the request (a fix run is told to make no
  commit, push, branch change, checkout, reset, stash, rebase, merge or tag).
  `agent_grant_level::edits_worktree` is the fourth grant.
- **Application**: `local_draft_change_host` runs the flow on the effect,
  decision and agent lanes: facts, grant question, record, uncaptured
  question, launch (`self_review_loop`, resumed Changes session), observe,
  compare, report, and the turns recorded on the draft's Changes session.
  Keep selects the file for the next candidate; Revert writes through
  `worktree_file_port` (`replace`, new `create` and `remove`, each refusing a
  file that is no longer what the run left). `local_changes_host` holds Save,
  Commit… and Push with the reason while a run runs. The launch passes the
  grant as Claude `Write`/`Edit` rules under the worktree or a Codex profile
  that writes only there, names the worktree as the checkout (its own agent
  settings never load), and refuses a grant whose worktree the launch does not
  name.
- **Git adapter**: `refs` (`for-each-ref` over heads and tags); `create`
  (temporary file linked into place, refusing an existing file) and `remove`
  (only when the bytes are still the expected ones).
- **Qt**: Ask for a change… (agent accent) and the Edits this worktree toggle
  (no accent) in a local draft's whole-change chat only; the changes card
  with each file's letter and path (shortened in the middle, whole path as
  tooltip), Keep, Revert, the refusal, the report and the agent's account as
  its claim, its rows scrolling within a bounded height.
- **Composition**: the desktop remembers the grant per draft and agent in the
  profile's `agent-worktree-grants.txt`; a declined grant is not remembered.
  The local draft runner gives a change run its grant and runs it in the
  worktree with a 60-minute limit.
- RFC-BPR-0104 carries the amendment "a local draft's worktree may be edited"
  (pack amendment A2).

Not done here, by scope: Fix on a Local comment and on a finding card
(BPR-2069), history runs (BPR-2070), the owner's look (AC12, BPR-2070). A
change run passes no scratch folder: RFC-BPR-0115 says writes are confined to
the worktree "plus its scratch folder when that is on"; a change run has no
check copy to hold one, so nothing outside the worktree is writable. Recorded
for the closeout (BPR-2071) to judge.

### Evidence (revision `e3d52eed9`)

| Criterion | Command | Result |
|---|---|---|
| AC01 (Ask for a change…; grant asked once, declining starts nothing; a pull request review offers neither) | `ctest --preset dev -R '^(local_draft_change_run\|qt_local_change_card\|application_agent_launch_policy)$'` | pass: `grant_is_asked_once`, `refused_before_asking`; the chat without a change dispatch hides both controls; a launch without the grant carries no write rule or profile |
| AC02 (exclusions while a run runs; candidate unchanged until refresh) | `ctest --preset dev -R '^(local_draft_change_run\|core_local_draft_change_run)$'` | pass: `exclusions` (Save, Commit…, Push held with the reason, Save writes nothing) and `edits_creates_and_deletes` (a second run refused with the reason). The change host makes no candidate: Keep only reports the saved file to the workbench, and the candidate changes on the author's Refresh |
| AC03 (every changed file listed; Keep; Revert restores, removes, recreates, refuses a file changed since) | `ctest --preset dev -R '^(local_draft_change_run\|core_local_draft_change_run\|qt_local_change_card)$'` | pass: `edits_creates_and_deletes` against a real repository |
| AC04 (moved head, other branch and tag reported by name) | `ctest --preset dev -R '^(local_draft_change_run\|core_local_draft_change_run)$'` | pass: `head_and_refs_reported` (a commit, `branch -f other`, tag `v9`) |
| AC11 (tour runs and hooks unchanged; accent only on Ask for a change…) | `ctest --preset dev -R '^(application_agent_launch\|application_agent_launch_policy\|qt_local_change_card\|qt_tour_side_chat_width_scale_.*)$'` | pass |

Gates: `architecture_boundaries` pass; `application_review_round_trip_composition_contract` pass after the reseal; `python3 scripts/verify_documentation.py --root .` DOCUMENTATION_OK; clang-format 22 on every touched file.
