---
schema: "implement-rfc.card.v1"
id: "BPR-2569"
title: "Verify and close RFC-BPR-0144"
status: "Done"
rfcs: ["RFC-BPR-0144"]
depends_on: ["BPR-2567", "BPR-2568"]
closeout_for: ["RFC-BPR-0144"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0021-close-status-and-one-button.md","draft_title":"Close status and one button per raise"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"a84fc5df6","evidence":{"kind":"command","detail":"core_babysat_status: the core assembles the status from the babysat read and prepared answers with no agent run: where it stands (move, checks, reviews, branch, response stage), what is wrong with an agent's answer marked as its claim and its full text kept, what the button will do; deterministic for equal inputs. qt_babysitting_status_widgets: the dialog shows the claim in the agent's voice, opening in full on request, one primary default button with its Will line, and Check now beside it. application_babysitting_public_path: the move word, the line menu, the Home row menu and the Pull Request menu open the status of the composed window's babysat pull request, Check now reads at once, and the notification's click opens the status (its Fix the failure opens the pull request). application_babysitting_host test_check_now_reads_at_once."}},{"criterion":"AC02","outcome":"pass","revision":"a84fc5df6","evidence":{"kind":"command","detail":"core_babysat_status, one test per row of the button table: did not finish, and failed with an agent saying flaky or unrelated -> Rerun (Open on GitHub where rerun is not offered or permitted); caused or no answer -> Fix the failure; Returned, and a proposal or result waiting -> Address feedback; behind a base that must be merged in -> Merge the base in; conflict -> Open the conflict; Still waiting -> Ask again; Ready -> Open on GitHub; Not watched -> Check now; plus precedence among standing raises."}},{"criterion":"AC03","outcome":"pass","revision":"ec8083a9b493b31e98cda25d3642550864261bda","evidence":{"kind":"command","detail":"application_babysitting_host and core_babysat_status verify all three presses, a fresh read, the one-shot grant, lost answers, approval dismissal and changed facts. github_mutation_contract and github_babysat_read verify one fixed user request or one group request, response identity and refusal. live_session_course.py --reminder --cleanup --approve none on BPR-Test #263 recorded one pressed Ask again, one sent act, no preparation and no second send after Check now. Both accounts confirmed the same pending reviewer. BPR-2557 AC11 covers the shared live rerun and merge effects on #205 with automatic grants. Manual rerun and merge presses are covered locally."}},{"criterion":"AC04","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"command","detail":"Status and Home open the right proposal or result. Fix the failure reaches feedback. Open the conflict highlights the local merge control without invoking it. The application courses counted no new GitHub mutation."}},{"criterion":"AC05","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"command","detail":"Core and host tests distinguish a viewed pull request from an unattended one. The desktop course opened the raised stage once and counted two files and four replies only after delivery completed."}},{"criterion":"AC06","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"command","detail":"Only a press can start implementation, iteration or publication. Waiting after a published response raises nothing. Checked in the core, host and desktop response courses."}},{"criterion":"AC07","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"command","detail":"The application course covers the one-time folder offer without a local draft. Check now and the three GitHub actions need no local worktree."}},{"criterion":"AC08","outcome":"pass","revision":"a84fc5df6","evidence":{"kind":"command","detail":"application_babysitting_public_path: with a required check failed the raised Babysitting line shows Fix the failure without hover, with its tip and in the focus chain; the count of raised, unseen babysat pull requests is 1 on the application's icon badge and in the tray's tip, and looking clears it. qt_babysitting_status_widgets: a line with nothing raised has no button; a press on its way disables it. The count is drawn on the tray or menu bar item's icon as a disc with the number."}},{"criterion":"AC09","outcome":"pass","revision":"791cd4578e671c10aaf87690c0b38b1f2d21d6a2","evidence":{"kind":"observation","detail":"Owner accepted the proposal and ready result in 6fabe88333ae6bddd8d6c3b90a0f2644. The earlier status and row button are on BPR-2567."}}]
---

# BPR-2569: Verify and close RFC-BPR-0144

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0144](../../rfcs/RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`.

Acceptance assessment for the status, the one-write buttons and the hand-off to Address feedback.

## Intended verification

Judge every criterion on the composed application with the fixture agent. The one-write buttons are observed once on `MikeMarcin/BPR-Test` through an independent read, with the test account as the reviewer to ask again; what it creates it closes.

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** A babysat pull request's status opens from its Home mark, a raise's notification and the Pull Request menu, and states where it stands including where its response stands, what is wrong with the agent's claims marked as such, what the button will do and exactly one primary button; Check now reads the pull request at once; and no agent run starts to produce the status. | Open from Home, a notification and the Pull Request menu. Check now and claims verified without a run. | Pass | `a84fc5df6` |
| **AC02:** For each row of the button table, a fixture raise with those facts shows that button and no other as primary, decided by the core. | Core table and Qt primary button, including the prepared verdicts. | Pass | `a84fc5df6` |
| **AC03:** Rerun, Merge the base in and Ask again each send one write under a one-shot grant on a fresh read and never twice after a lost answer; and a pressed Merge the base in whose status said an approval would be dismissed is sent. | Fresh read, pressed grant, dismissal warning, single send and loss handling. See live and fixture coverage below. | Pass | `ec8083a9b` |
| **AC04:** Address feedback and Fix the failure on a raise open the workflow at its current stage, onto a prepared evaluation where there is one, and Open the conflict opens the local draft at Merge target in; none of them writes to GitHub. | Correct stage for both handoffs. Conflict opens the local draft. No write. | Pass | `791cd4578` |
| **AC05:** A run of the workflow that ends on a babysat pull request while I am not looking at it raises once, says what is ready and opens that stage; one that ends while I am looking at it raises nothing. | One raise away from the pull request and none while looking. | Pass | `791cd4578` |
| **AC06:** Babysitting starts no Implement, Iterate or publication, and a published response that makes the row Waiting raises nothing. | No automatic implementation, iteration, publication or raise after publishing into Waiting. | Pass | `791cd4578` |
| **AC07:** Turning Babysit on for a pull request with no associated local draft offers the folder once, and without one Rerun, Merge the base in, Ask again and Check now still work. | One folder offer. Check now and the three writes work without a draft. | Pass | `791cd4578` |
| **AC08:** A raise's notification says what is wrong, opens the status and offers no write; the count of raised, unseen babysat pull requests shows on the application's icon and its menu bar or tray item and clears when I look; and a raised row shows its button without hover. | Notification, icon, tray, Home row and unseen count. | Pass | `a84fc5df6` |
| **AC09:** On a frozen build with the fixture agent, the owner accepts the status, the button on a raised row, a raise that opens a proposal and a raise that opens changes and replies ready to publish. | Owner accepted the status, raised row and both handoffs on the fixture builds. | Pass | `791cd4578` |

## Verification on 2026-12-13

The 25 focused dev checks at `ec8083a9b` passed. They include the core
button and preparation rules, application host, SQLite, both Qt widgets,
the GitHub read, mutation and transport contracts and the desktop courses
for startup, preparation, updates, status and feedback. [[BPR-2567]] and
[[BPR-2568]] record the individual checks and four owner judgments.
The corrected status supersedes the first layout the owner rejected.

### AC03 coverage

- `application_babysitting_host` verifies the three manual actions,
  including sending the merge after its approval warning. It checks the
  grant, fresh facts, durable record before transmission and no duplicate
  after a lost answer. A stale or failed read sends nothing.
- [[BPR-2557]] AC11 independently observed the shared effects on
  `MikeMarcin/BPR-Test` #205 at `7e0023788`. The timed-out job had one
  rerun and the merge had the expected two parents. That run used the
  automatic grants. Its permission to enable Actions and strict base
  checks was for that run only. The manual rerun and merge were verified
  locally. No repository settings or collaborators changed in this run.
- The author and test account read #260 through #263 independently.
  GitHub would not accept the initial REST request on #260. On #261 the
  test account had already reviewed and was pending, but the app could
  not confirm its reminder. On #262 REST refused the non-collaborator
  with 422 while the existing People union mutation succeeded.
- `tests/end_to_end/live_session_course.py --reminder --cleanup --approve none`
  with the offscreen `live_second_account_course` at `ec8083a9b` used
  a disposable profile on #263, head `fce2a8293a85`. Only the wait interval
  was shortened to one second. The author pressed Check now and Ask
  again. The app recorded one press and one sent act, no preparation,
  and no duplicate on the following read. The answer identified the
  pull request and reviewer. Both accounts still saw only `MikeMarcinTest`
  pending. The original review was unchanged and no comments appeared.
  The drafts closed and their branches were removed. This establishes
  the request. Delivery of a second notification is unconfirmed.
- A single user now uses the existing fixed `RequestReviews` document
  bound to the fresh user and pull request nodes. A group uses one REST
  request, with team slugs separate from logins. REST may still refuse a
  group containing a non-collaborator. There is no fallback write.
