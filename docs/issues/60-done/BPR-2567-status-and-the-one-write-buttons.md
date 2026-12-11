---
schema: "implement-rfc.card.v1"
id: "BPR-2567"
title: "Status and the one-write buttons"
status: "Done"
rfcs: ["RFC-BPR-0144"]
depends_on: ["BPR-2553", "BPR-2555", "BPR-2556"]
metadata: {"criteria":["AC01","AC02","AC03","AC08"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0019-status-and-the-one-write-buttons.md"}
acceptance: [{"criterion": "AC01", "outcome": "pass", "revision": "a84fc5df6", "evidence": {"kind": "command", "detail": "core_babysat_status: the core assembles the status from the babysat read and prepared answers with no agent run: where it stands (move, checks, reviews, branch, response stage), what is wrong with an agent's answer marked as its claim and its full text kept, what the button will do; deterministic for equal inputs. qt_babysitting_status_widgets: the dialog shows the claim in the agent's voice, opening in full on request, one primary default button with its Will line, and Check now beside it. application_babysitting_public_path: the move word, the line menu, the Home row menu and the Pull Request menu open the status of the composed window's babysat pull request, Check now reads at once, and the notification's click opens the status (its Fix the failure opens the pull request). application_babysitting_host test_check_now_reads_at_once."}}, {"criterion": "AC02", "outcome": "pass", "revision": "a84fc5df6", "evidence": {"kind": "command", "detail": "core_babysat_status, one test per row of the button table: did not finish, and failed with an agent saying flaky or unrelated -> Rerun (Open on GitHub where rerun is not offered or permitted); caused or no answer -> Fix the failure; Returned, and a proposal or result waiting -> Address feedback; behind a base that must be merged in -> Merge the base in; conflict -> Open the conflict; Still waiting -> Ask again; Ready -> Open on GitHub; Not watched -> Check now; plus precedence among standing raises."}}, {"criterion": "AC03", "outcome": "pass", "revision": "a84fc5df6", "evidence": {"kind": "command", "detail": "application_babysitting_host: a pressed Rerun is read for just before, recorded and stored before it is sent, sent once under its own one-shot babysitting_press grant (no babysitting grant needed) and read again after; a second press while one is on its way is not taken; Ask again after a lost answer is never sent again and the log says why; a pressed Merge the base in whose status said alice's approval would be dismissed is sent; a press whose facts changed, or a failed read, sends nothing. core_babysat_status: confirm_babysat_press refuses a lost or sent act and unpushed local commits. github_mutation_contract: Ask again is exactly POST /repos/{o}/{r}/pulls/{n}/requested_reviewers with the sorted logins, 201 done, 422 refused, 5xx unknown. sqlite_babysitting_store (version 4) keeps an Ask again record and the pressed log entries. Live on MikeMarcin/BPR-Test (probe PR #206, closed, branch deleted): the endpoint answers a non-collaborator 422, which the contract classifies as refused."}}, {"criterion": "AC08", "outcome": "pass", "revision": "a84fc5df6", "evidence": {"kind": "command", "detail": "application_babysitting_public_path: with a required check failed the raised Babysitting line shows Fix the failure without hover, with its tip and in the focus chain; the count of raised, unseen babysat pull requests is 1 on the application's icon badge and in the tray's tip, and looking clears it. qt_babysitting_status_widgets: a line with nothing raised has no button; a press on its way disables it. The count is drawn on the tray or menu bar item's icon as a disc with the number."}}]
---

# Status and the one-write buttons

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0144](../../rfcs/RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md), criteria `AC01`, `AC02`, `AC03`, `AC08`.

The status of a babysat pull request, assembled by the core from observed facts and prepared answers with no further agent run: where it stands, including where its response stands, what is wrong, what the button will do and one primary button; Check now; core's choice of the button for each raise; Rerun, Merge the base in and Ask again as pressed writes under the one-shot grant, on a fresh read, never sent twice, with what a pressed merge of the base will cost stated beforehand; the notification that says what is wrong and opens the status; the count of raised, unseen babysat pull requests on the application's icon and its menu bar or tray item; and the button on a raised Home row without hover. The buttons that open Address feedback are chosen here and wired by the hand-off card. A design round for the status comes first. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests, one per row of the button table. Contract and host tests for the three pressed writes, including a lost answer. Qt tests through the composed window for the status, the row button and the count. Uses the rerun and update-branch mutations of the acts cards and the existing reviewer request.

## Checkpoint, 2026-12-10

Delivered on `worktree-agent-a8bb01f8125ad7388`: f5193eed0 (core, host,
GitHub, store), fe328807a (Qt and composition), a84fc5df6 (app manifest
reseal and renders). The Qt work was done with the `frontend-design` skill
loaded.

- The core: `bpr/core/babysat_status.hpp` (`babysat_status_of`,
  `babysat_raised_unseen_count`, `confirm_babysat_press`) and Ask again
  (`babysat_act_kind::ask_again`), the `pressed` and `press_not_sent` log
  reasons and `decline_babysat_press` in `babysitting.hpp`.
- The host: `babysitting_host::press` and `check_now`, a one-shot
  `babysitting_press` grant consumed at send, the last read of each babysat
  pull request in the projection.
- GitHub: `request_reviewers_again`, REST POST `requested_reviewers` with the
  awaited logins. The existing `request_reviews` is GraphQL for one user by
  node id; the babysat read has logins only, so the REST request is the one
  that fits.
- Qt: `babysitting_status_dialog`, the line's button, Babysitting Status on
  the line, row and Pull Request menus, the count (`qt::show_babysat_count`).

Left for others: prepared answers and the response's stage have no
production source yet (BPR-2563, BPR-2568), so the window passes none and
Rerun on an agent's verdict, Address feedback on a waiting proposal and the
claim lines are exercised by the core and widget tests only. Address
feedback, Fix the failure and Open the conflict open the pull request until
BPR-2568 wires them. Whether re-requesting an already pending reviewer
notifies them again could not be checked live (the test account is not a
collaborator on BPR-Test).

Parked on the owner's look (the design round the scope asks for first):
offscreen renders, light and dark, from
`babysitting_status_widgets --render PREFIX`: the status for Rerun with the
agent's claim (closed and opened), Merge the base in with the approval it
dismisses, Ask again; and the raised Babysitting line before and with its
button.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).


Owner verdicts, attended review e1af33f949adb4a57c620481ac3cc65a, 2026-12-10: the raised line's button, Accept. The Babysitting Status dialog layout, Reject: "Can you have a deep worker make it look nicer." A frontend design pass follows.

## Design pass on the status dialog, 2026-12-10

Delivered on `worktree-agent-ae1dd72a36072c110` (19b0b555f), with the
`frontend-design` skill loaded. The raised line and its button are untouched.
Only the Qt adapter's dialog and its widget course changed: no core, host or
`src/app` change, the core's words as they were, and the dialog's accessors
and presentation call as they were, so the composed course needed no change.

- What is wrong is the dialog's one toned card, in the colour of its raise
  (red for a failure or a conflict, amber for what waits on me, green for
  ready, the accent for a proposal with nothing raised), each thing behind
  the dot a raised line wears on Home. An agent's claim is a quotation under
  the thing it is about; its answer opens there, and one longer than twelve
  lines scrolls inside the card. The title "What is wrong" is gone from the
  face and is the card's accessible name.
- Where it stands is a ledger: each line keeps the core's whole text and is
  drawn as a name and its value. Its heading carries when it was read, and
  Check now moved there from the button row, beside the time it changes.
- The decision is a band at the foot: what the button will do, then that
  button, alone with Close in the platform's order.
- The dialog is one measure wide and as tall as what it shows. It takes its
  height in the same turn when an answer opens or a later read is presented,
  and an answer left open stays open while the same pull request is
  presented again (RFC-BPR-0136).

`qt_babysitting_status_widgets` holds the shape and
`babysitting_status_widgets --render PREFIX` draws each state, light and
dark: Rerun closed and opened, Merge the base in, Ask again, and now nothing
wrong, ready, a proposal waiting, several failures and a press on its way.
AC01's recorded evidence says "Check now beside it"; at the next recording
it is "Check now by the time it was read".

Parked on the owner's look at the second design: one Accept or Reject on the
dialog, from the native renders beside the first design's.


Owner verdict, attended review de835f6fad28e7a31cfaf933f6d1bb0a, 2026-12-10: the second design, Accept.
