---
schema: "implement-rfc.card.v1"
id: "BPR-2572"
title: "Implement, the result and iterating again"
status: "In Progress"
rfcs: ["RFC-BPR-0145"]
depends_on: ["BPR-2571", "BPR-2068", "BPR-2109", "BPR-2110"]
metadata: {"criteria":["AC04","AC05","AC06"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0024-implement-the-result-and-iterating-again.md"}
---

# Implement, the result and iterating again

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md), criteria `AC04`, `AC05`, `AC06`.

Implement as one press: dispositions accepted as shown, my answers in the brief, one change run over the items to fix under RFC-BPR-0115's rules, then the reply drafting and the drafted commit subject and description, with nothing asked in between and Stop throughout. The result: the changes with their attribution, a file not reverted counted as kept, and what was not done. Iterate… on the result as a further turn of the same Changes session followed by a redraft of the replies it affected, marking what changed and leaving what I edited by hand unless selected. Drafted replies as ordinary draft replies marked as the agent's until edited. Builds on change runs (BPR-2068), the fix run (BPR-2109) and reply drafts (BPR-2110). Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Host tests with the fixture agent for the chain, a run that could not fix one item, Stop mid-run, and two rounds of Iterate… after hand edits to a file and a reply. A test that no commit, push or post happens anywhere in this card. Qt tests for the result.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Implementation (2026-12-11)

`frontend-design:frontend-design` was loaded before the Qt work. The result
keeps BPR-2607's language: the parts in `feedback_parts.hpp`, the stage rail
and one filled decision in the foot; Iterate… stays a quiet chip that opens
the field.

- **Core.** `feedback_result.hpp`: `implement_items`, the agent's drafted
  replies as a `feedback_replies_record` on the local draft (round, item,
  body, redrafted), `agent_drafted` (the reply still holds the agent's words),
  `feedback_not_done_items` (could not, said nothing, waits for my answer),
  `brief_feedback_result_iteration` (my words the question; the items, the
  result so far and my earlier rounds quoted after it; make no commit),
  `feedback_leave_data`, `feedback_redraft_items` and `feedback_changed_since`.
  `feedback_fix_record` keeps my words per round (`Words`, `WordsRun`); the
  reply brief asks for the commit's subject and description when the run
  changed something, and the reader bounds them. `hand_edited` names the
  files an earlier run changed that no longer hold what it, or its revert,
  left.
- **Application.** A change run asked to leave hand edits names them to the
  agent as quoted data and puts back any it changed anyway, saying so on the
  run's card ("Left as you edited it"). The workbench records the drafted
  replies and offers the drafted commit to the commit box
  (`local_changes_host::offer_message`); nothing commits. A redraft replaces
  an unsent reply's words (`draft_thread_replies(..., aReplace)`).
- **Qt.** Implement chains fix run, then replies and commit words; Stop ends
  the chain. On Changes and replies, Iterate… is a further turn of the
  Changes session, then the affected replies are redrafted. The change card
  counts a file not reverted as Kept, with Revert as its one choice. A Not
  done part leads the list. Reply notes read "Drafted by the agent" until
  edited, and Changed marks what the latest round reported or redrafted.

Carry-over checked: the `Fixed` stage fact staying true while a fixed item is
still listed is a publication matter. This card posts nothing, so it stays
for [[BPR-2574]] to clear on publication.

Limits: files are chosen through their items (selecting an item chooses the
files its report names). Hand-edit protection covers the last run's files
within a session; it is not kept across a restart.
