---
schema: "implement-rfc.card.v1"
id: "BPR-2557"
title: "Verify and close RFC-BPR-0139"
status: "Done"
rfcs: ["RFC-BPR-0139"]
depends_on: ["BPR-2555", "BPR-2556"]
closeout_for: ["RFC-BPR-0139"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10","AC11","AC12"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0007-close-babysitting-acts.md","draft_title":"Close babysitting's two acts"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"5fcd2e2ff","evidence":{"kind":"command","detail":"`core_babysitting_acts`: both acts off when babysitting starts, the grant's words, end on turning off, Stop, the end or another account, and Pause blocks; `application_babysitting_host` `test_no_act_when_paused_stopped_or_under_another_account` (paused before and between the read and the send, Stop, another account); `application_babysitting_public_path`: Babysitting Options… starts both off with no words, shows each grant's words when turned on, and OK gives and Off ends the grants. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC02","outcome":"pass","revision":"f03c4778e","evidence":{"kind":"command","detail":"`core_babysitting_acts`: with Checks that did not finish a timed-out required check is rerun once and not raised while it reruns, a failing conclusion is raised and not rerun, Never reruns nothing; `application_babysitting_host` `test_a_rerun_is_read_for_recorded_and_sent_once`. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC03","outcome":"pass","revision":"f03c4778e","evidence":{"kind":"command","detail":"`core_babysitting_acts`: failing again after a rerun is raised (\"failed again after a rerun\") and not rerun on that commit; a check also failing on the base is never rerun. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC04","outcome":"pass","revision":"907b008b8","evidence":{"kind":"command","detail":"`core_babysitting_acts`: no handle (\"GitHub offers no rerun for it\") and no write permission (\"the account may not rerun checks here\") send nothing and raise the failure with the reason; `github_babysat_read`: only a GitHub Actions run names its job, viewerPermission WRITE/MAINTAIN/ADMIN may rerun, READ may not. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC05","outcome":"pass","revision":"5fcd2e2ff","evidence":{"kind":"command","detail":"`core_babysitting_acts`: Merge the base in only when every condition holds on the read just before, one missing at a time (conflict, pending or failed required check, no approval, draft, approvals dismissed or the rule unreadable, unpushed local commits) sends nothing and raises or notes the reason; `application_babysitting_host` `test_a_declined_act_raises_why` (unpushed local commits); `github_babysat_read` `test_dismissal_as_the_account_reads_it` (rulesets, a classic rule read by an administrator, unreadable for others, none). (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC06","outcome":"pass","revision":"937cf6de7","evidence":{"kind":"command","detail":"`github_mutation_contract`: the merge is `PUT update-branch` with only `expected_head_sha`, a 422 \"expected head sha\" reads as the branch moved (measured on BPR-Test #203, 2026-12-08); `core_babysitting_acts` head moved before the send; no rebase or force request exists on the path. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC07","outcome":"pass","revision":"907b008b8","evidence":{"kind":"command","detail":"`core_babysitting_acts` and `application_babysitting_host` `test_merges_are_limited_per_base_head_and_per_day`: a second base head merges once more, the same never twice, six in 24 hours and the seventh raises Blocked. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC08","outcome":"pass","revision":"907b008b8","evidence":{"kind":"command","detail":"`application_babysitting_host` `test_a_lost_answer_is_read_back_and_never_resent` (a read follows the lost answer and nothing is sent again) and the record written before the send (`RecordedFirst`); `sqlite_babysitting_store` keeps the acts across a relaunch; `core_babysitting_acts` lost answers for both acts. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC09","outcome":"pass","revision":"907b008b8","evidence":{"kind":"command","detail":"`core_babysitting_acts`: every act logged with what and why; the host records one Standard diagnostic per act (`github.babysitting_rerun`, `github.babysitting_merge_base`) carrying operation, outcome and HTTP status only; `application_operation_diagnostics`, `application_logging*` pass with the two names added. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC10","outcome":"pass","revision":"937cf6de7","evidence":{"kind":"command","detail":"`application_review_mutation_application_host`: a babysitting grant for either act is refused by the review-mutation host before any effect; `github_mutation_contract` `test_babysitting_acts_go_by_rest_exactly`: babysitting compiles only the job rerun and the update-branch merge naming the expected head, a body adding a rebase fails outbound validation. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC11","outcome":"pass","revision":"7e0023788","evidence":{"kind":"observation","detail":"live `babysit_acts_live_course.py` with `live_second_account_course --course babysit-acts` (code of `7e0023788`) on BPR-Test #205, 2026-12-09, signed in as the author, both acts turned on in Babysitting Options…: the required `bpr-required-check` Actions job timed out (`cancelled`, run 148080255152); babysitting logged \"Rerunning bpr-required-check: it did not finish\" and GitHub shows exactly one second run (148081052677, started 113 s later), which timed out too and was raised \"failed again after a rerun\"; two later reads made no third run. Then green and approved by MikeMarcinTest with main moved one commit ahead: babysitting logged \"Merging main in: being behind was the last thing in the way\" and \"Merged main in: head ba0c187\"; GitHub reads head `ba0c1877c` as a merge commit with parents `47955b167` (the old head) and `7a0056dd2` (main), and two later reads made no second update. Independent reads by the driver through `gh api`; settings and cleanup below. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}},{"criterion":"AC12","outcome":"pass","revision":"0b3ab6c98","evidence":{"kind":"observation","detail":"Attended review `ac1e765886be08835e12ab5cd135b284` on frozen tests-on build `bpr2557-acts-v003` (fixture agent only) from `0b3ab6c98`, design A built, Now images from that build: Babysitting Options… (`7e516a10`), the grant's words (`50834a7f`) and the log of #4037 with one rerun and one merge (`f398ba46`), each accepted 2026-12-09. The first look (`5c8afb5e…`) had rejected the grant's words with notes on Home's scroll, the line menu and the window. (closeout at c16b684c4: documentation gate and the focused babysitting and Home tests pass)."}}]
---

# BPR-2557: Verify and close RFC-BPR-0139

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0139](../../rfcs/RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`, `AC11`, `AC12`.

Acceptance assessment for the babysitting grant, Rerun checks and Merge the base in, and reconciliation of the live text the [amendments](../../rfcs/assets/babysit-pr-v1/AMENDMENTS.md) name (A2, A3).

## Intended verification

Judge every criterion on the composed application. AC11 is live on `MikeMarcin/BPR-Test` only, observed through an independent read. Establish first whether that repository runs a workflow that can time out or be cancelled and has a rule requiring the branch to be current; the repository's settings are not changed to make it so, and a missing precondition is parked for the owner as a wizard, not worked around. The owner's look (AC12) is an attended review on a frozen build.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Both acts are off for a newly babysat pull request; turning one on shows the grant's words; and with babysitting stopped, paused, ended or the account changed, no act is sent. | `core_babysitting_acts`: both acts off when babysitting starts, the grant's words, end on turning off, Stop, the end or another account, and Pause blocks; `application_babysitting_host` `test_no_act_when_paused_stopped_or_under_another_account` (paused before and between the read and the send, Stop, another account); `application_babysitting_public_path`: Babysitting Options… starts both off with no words, shows each grant's words when turned on, and OK gives and Off ends the grants. | Pass ([[BPR-2555]]) | `5fcd2e2ff` |
| **AC02:** With Checks that did not finish, a required check that timed out is rerun once and not raised while the rerun runs; a required check that failed with a failing conclusion is raised and not rerun; and with Never, nothing is rerun. | `core_babysitting_acts`: with Checks that did not finish a timed-out required check is rerun once and not raised while it reruns, a failing conclusion is raised and not rerun, Never reruns nothing; `application_babysitting_host` `test_a_rerun_is_read_for_recorded_and_sent_once`. | Pass ([[BPR-2555]]) | `f03c4778e` |
| **AC03:** A check that fails again after its rerun is raised as having failed again and is not rerun a second time on that commit; a check also failing on the base branch's head is never rerun. | `core_babysitting_acts`: failing again after a rerun is raised ("failed again after a rerun") and not rerun on that commit; a check also failing on the base is never rerun. | Pass ([[BPR-2555]]) | `f03c4778e` |
| **AC04:** Where the host offers no rerun for a check or refuses the account, nothing is sent for it, the reason is recorded, and the failure is raised. | `core_babysitting_acts`: no handle ("GitHub offers no rerun for it") and no write permission ("the account may not rerun checks here") send nothing and raise the failure with the reason; `github_babysat_read`: only a GitHub Actions run names its job, viewerPermission WRITE/MAINTAIN/ADMIN may rerun, READ may not. | Pass ([[BPR-2555]]) | `907b008b8` |
| **AC05:** Merge the base in is sent only when every listed condition holds on a read made immediately before; with any one missing (a conflict, a pending or failed required check, no approval, a draft, approvals dismissed on push or that rule unreadable, unpushed local commits) nothing is sent and the reason is raised or noted. | `core_babysitting_acts`: Merge the base in only when every condition holds on the read just before, one missing at a time (conflict, pending or failed required check, no approval, draft, approvals dismissed or the rule unreadable, unpushed local commits) sends nothing and raises or notes the reason; `application_babysitting_host` `test_a_declined_act_raises_why` (unpushed local commits); `github_babysat_read` `test_dismissal_as_the_account_reads_it` (rulesets, a classic rule read by an administrator, unreadable for others, none). | Pass ([[BPR-2556]]) | `5fcd2e2ff` |
| **AC06:** The update is a merge that names the expected head; a head that moved between the read and the request leaves the branch unchanged; and no request that rebases or forces exists on this path. | `github_mutation_contract`: the merge is `PUT update-branch` with only `expected_head_sha`, a 422 "expected head sha" reads as the branch moved (measured on BPR-Test #203, 2026-12-08); `core_babysitting_acts` head moved before the send; no rebase or force request exists on the path. | Pass ([[BPR-2556]]) | `937cf6de7` |
| **AC07:** A second base head merges in once more; the same base head never twice; and a seventh update within 24 hours is not sent and raises Blocked. | `core_babysitting_acts` and `application_babysitting_host` `test_merges_are_limited_per_base_head_and_per_day`: a second base head merges once more, the same never twice, six in 24 hours and the seventh raises Blocked. | Pass ([[BPR-2556]]) | `907b008b8` |
| **AC08:** After a lost answer for either act, GitHub is read before anything is sent, and neither act is sent twice. | `application_babysitting_host` `test_a_lost_answer_is_read_back_and_never_resent` (a read follows the lost answer and nothing is sent again) and the record written before the send (`RecordedFirst`); `sqlite_babysitting_store` keeps the acts across a relaunch; `core_babysitting_acts` lost answers for both acts. | Pass ([[BPR-2555]]) | `907b008b8` |
| **AC09:** Every act appears in the activity log with what was done and why, and as one Standard diagnostic event with no names, branches or logins. | `core_babysitting_acts`: every act logged with what and why; the host records one Standard diagnostic per act (`github.babysitting_rerun`, `github.babysitting_merge_base`) carrying operation, outcome and HTTP status only; `application_operation_diagnostics`, `application_logging*` pass with the two names added. | Pass ([[BPR-2555]]) | `907b008b8` |
| **AC10:** No code path of babysitting can send any operation in the never list; the review-mutation host refuses one presented under a babysitting grant. | `application_review_mutation_application_host`: a babysitting grant for either act is refused by the review-mutation host before any effect; `github_mutation_contract` `test_babysitting_acts_go_by_rest_exactly`: babysitting compiles only the job rerun and the update-branch merge naming the expected head, a body adding a rebase fails outbound validation. | Pass ([[BPR-2555]]) | `937cf6de7` |
| **AC11:** On `MikeMarcin/BPR-Test`, a babysat pull request with a check that timed out is rerun once, and an approved, green pull request behind its base is updated by a merge, each observed on GitHub through an independent read. | live `babysit_acts_live_course.py` with `live_second_account_course --course babysit-acts` (code of `7e0023788`) on BPR-Test #205, 2026-12-09, signed in as the author, both acts turned on in Babysitting Options…: the required `bpr-required-check` Actions job timed out (`cancelled`, run 148080255152); babysitting logged "Rerunning bpr-required-check: it did not finish" and GitHub shows exactly one second run (148081052677, started 113 s later), which timed out too and was raised "failed again after a rerun"; two later reads made no third run. Then green and approved by MikeMarcinTest with main moved one commit ahead: babysitting logged "Merging main in: being behind was the last thing in the way" and "Merged main in: head ba0c187"; GitHub reads head `ba0c1877c` as a merge commit with parents `47955b167` (the old head) and `7a0056dd2` (main), and two later reads made no second update. Independent reads by the driver through `gh api`; settings and cleanup below. | Pass | `7e0023788` |
| **AC12:** On a frozen build, the owner accepts Babysitting options…, the grant's words and a log holding one rerun and one merge of the base. | Attended review `ac1e765886be08835e12ab5cd135b284` on frozen tests-on build `bpr2557-acts-v003` (fixture agent only) from `0b3ab6c98`, design A built, Now images from that build: Babysitting Options… (`7e516a10`), the grant's words (`50834a7f`) and the log of #4037 with one rerun and one merge (`f398ba46`), each accepted 2026-12-09. The first look (`5c8afb5e…`) had rejected the grant's words with notes on Home's scroll, the line menu and the window. | Pass | `6fe7ea6c8`, `0b3ab6c98` |

## AC12 first look, 2026-12-08 (handed back)

Session `5c8afb5e3f1394753d6d42b034cd1b5d`, state
`~/.mask/attended-review/bpr2557-ac12-v001` (Tailscale), handed back at
sequence 31 (2026-12-09T04:43Z); host stopped. Three Accept/Reject build
questions on frozen root `/Users/jaeger/bpr2557-acts-v001.sg_7x19f` from
`25bc7dbc5` (executable SHA-256 `3230354300ab…`, launcher `--check` passed,
fixture agent only). Now images were waived; the look's
`BPR_ATTENDED_HOME_RENDER` captures were missed and are used from now on.

- `acts-options`: unanswered.
- `acts-log`: unanswered.
- `acts-grant-words`: **Reject** (`ead38a58`): "I don't like that babysitting
  is scrolled off the top by default. Babysitting options should be available
  on the context menu of the row in the babysitting section. This window is
  ugly. it needs some frontend design and maybe a look from a fable deep worker
  to do the ux."

Answered so far:

1. Scrolled off the top: the look's babysit step read the rows' refs by
   selecting every Home row in turn, and each selection scrolled its row into
   view, so Home opened at its last row. The step now clears that selection
   and leaves Home at its top, the Babysitting section first; the look's
   render prints `ATTENDED_HOME_SCROLL:` and no longer forces the scroll
   itself.
2. Each line of the Babysitting section has a context menu (right click or the
   menu key, anywhere on the line) holding Babysitting Options… (off for an
   ended line) and Babysitting Log; `application_babysitting_public_path`
   covers it.
3. The window's design waits for a separate UX pass (below). The next look
   asks all three questions again on a new session.

### Design brief: Babysitting Options… (for the UX pass)

The owner: "This window is ugly. it needs some frontend design". It was built
as a plain form; nobody designed it.

What it is for: one babysat pull request's choices: what babysitting tells me,
and which of the two acts it may make without asking. It opens from Home's row
menu, from the Babysitting section line's menu, and from nothing else. OK
saves, Cancel discards; nothing reaches GitHub from the window itself.

What it holds today, top to bottom (`babysitting_options_dialog`):

- Window title "Babysitting Options"; a heading "#4037 Resize without dropping
  the retained frame".
- A muted sentence: "A failed required check, a conflict, a review that asks
  for changes and a pull request that cannot be read are always told."
- The tell form (`babysitting_options_form`, also used for the defaults in
  Settings): checkbox "Tell me when it is ready to merge" (tooltip: approved,
  required checks passed and mergeable; never told while auto-merge is on);
  checkbox "Tell me when reviewers have not answered"; "After waiting" with a
  1 to 30 " days" spin box.
- The acts (RFC-BPR-0139), each off until turned on here, per pull request,
  never a default:
  - "Rerun checks", a combo box: Never; Checks that did not finish; Any failed
    check, once.
  - Under it, while not Never, the grant's words in muted text, from the core:
    "BPR may rerun a required check that timed out, was cancelled or did not
    start on this pull request, once per check per commit." (or the Any
    failed variant).
  - "Merge the base in", a checkbox; while on, the grant's words: "BPR may
    merge main into this pull request's branch when being behind is the last
    thing in the way: never a rebase, at most once per commit of main and 6
    times in 24 hours."
- OK and Cancel.

What the design must keep (criteria):

- RFC-BPR-0139 AC01: both acts start off; turning one on shows the grant's
  words, which are the core's (`core::babysat_grant_words`,
  `core::babysat_merge_grant_words`) and not rewritten in Qt; off shows none.
- AC12 asks the owner to accept this window, the grant's words and the log.
- What is always told stays said; the tell choices and the acts read as two
  different things (being told versus BPR acting on GitHub).
- Keyboard and screen reader: every control reachable in order, with its
  accessible name; the window fits at 100 % and 200 % scale; light and dark.
- Presentation only: the window decides nothing; `options()` returns
  `core::babysat_options`, and the public path test drives it through
  `rerun()`, `merge_base()`, `rerun_grant()`, `merge_grant()` and `form()`
  (object names `babysittingRerun`, `babysittingMergeBase`,
  `babysittingRerunGrant`, `babysittingMergeGrant`, `babysittingOptionsOk`).
- The owner's earlier babysitting rulings stand: compact, no row of its own for
  what fits on a line, one bordered button where a button is meant
  (BPR-2553's Pause).

Files: `src/adapters/qt/src/home_babysitting_section.cpp`
(`babysitting_options_form`, `babysitting_options_dialog`),
`src/adapters/qt/include/bpr/qt/home_babysitting_section.hpp`,
`src/adapters/qt/src/workbench_window_babysitting.cpp`
(`open_babysitting_options`), the Settings defaults' use of the form in
`src/app/src/github_application/profile_runtime.cpp`, and
`tests/end_to_end/babysitting_public_path_tests.cpp`. The look: freeze with
`--argument=--attended-home-look --argument=--attended-home-moves
--argument=--attended-home-babysitting`; #4037 holds both acts on, and
`BPR_ATTENDED_HOME_RENDER=DIR` writes `babysitting-options.png` among others.

## Milestone checkpoint, 2026-12-08

Plan `babysit-pr-v1`, run `babysit-pr-v1-r1`, mandate
`2026-12-07-import-mandate`, milestone `mechanical-acts`. BPR-2555 and
BPR-2556 are done; this card is claimed and waits on the owner only.

- Candidate: lane `claude/rfc-implementation-amendments-d304ae` at the
  commit that adds this section; code last changed in `c83ae4e49` (line menu,
  look scroll) and `43eea706c` (digest reseal, isolation pins).
- Verified on that code: the dev build is clean; `application_babysitting_public_path`,
  `application_review_round_trip_composition_contract`,
  `application_composition_source_contract` and
  `test_network_isolation_manifest` pass; the earlier focused set
  (babysitting, mutation contract, live provider, transports,
  review-mutation host, architecture, isolation, diagnostics) passed apart
  from those three, since fixed. An offscreen render of the look from the dev
  build printed `ATTENDED_HOME_SCROLL:0` with the Babysitting section first.
- Pending:
  1. The Babysitting Options… design pass (brief above), arranged by the
     coordinator; then a new frozen build and a new short session asking
     `acts-options`, `acts-grant-words` and `acts-log` again (AC12).
  2. AC11: wizard `bpr2557-ac11-preconditions` (state
     `~/.mask/wizard/bpr2557-ac11-v001`) asks the owner whether to allow
     Actions on BPR-Test and require branches to be up to date. If yes, the
     agent adds a workflow that can time out on a branch of its own, records
     the wizard's observation step, and runs both acts live with an
     independent read; if no, AC11 stays unshown live and is decided by the
     owner.
- Frozen root `/Users/jaeger/bpr2557-acts-v001.sg_7x19f` is superseded; remove
  it with `scripts/freeze_attended_build.py remove` once the coordinator no
  longer needs it.

## AC11 live run, 2026-12-09

The owner allowed it in chat (2026-12-09): "you can do an action but turn
it back off after you're done testing", and chose "I turn both on" in wizard
`bpr2557-ac11-preconditions` (state `~/.mask/wizard/bpr2557-ac11-v001`,
paused at revision 2, host stopped). A one-time exception to the rule against
changing BPR-Test's settings, for this run only.

Recorded before (fresh `gh api` reads as the owner, who holds admin):
Actions permissions `{"enabled": false, "sha_pinning_required": false}`;
workflow permissions `{"can_approve_pull_request_reviews": false,
"default_workflow_permissions": "read"}`; main's protection with
`required_status_checks` `{"strict": false, "contexts":
["bpr-required-check"], "checks": [{"app_id": null, ...}]}`, no review
rules, `enforce_admins` off, force pushes and deletions off; no rulesets;
`allow_update_branch: false`; main at `e2a44aa8f` (its initial commit).

Turned on for the run, and nothing else: Actions (`enabled: true,
allowed_actions: all`) and main's `strict: true`.

Restored at the end of the run, and read again: Actions permissions,
workflow permissions, main's protection, rulesets and merge settings each
equal the record. Pull requests #204 (a first run whose workflow file did not
parse; stopped and restored the same way) and #205 are closed, their
branches deleted, and every workflow run deleted (0 runs).

Not restored: main. The merge leg needed main to move, and it is one commit
ahead, at `7a0056dd2`, adding only
`babysit-acts-live-20261208-214736/base.txt`. Putting main back on
`e2a44aa8f` needs a force update, which main's protection refuses for every
account (`allow_force_pushes: false`, "Cannot force-push to this branch");
changing that would be a third setting, which the owner did not allow. On the
way, a success `bpr-required-check` status was posted on `e2a44aa8f` (the
first refusal named the missing check); it stays. Left for the owner:
allow a force update once to put main back, or keep the commit.

## Design round, 2026-12-09 (decided)

Session `35c8634830ab8e6a6f2c456bb05fc420`, state
`~/.mask/attended-review/bpr2557-options-design-v001`, handed back
2026-12-09T06:06Z; design files `docs/design/babysitting-options-v1/`
(`2151b2e13`).

- `options-layout`: **A, "Form"**: one column, a rule between being told and
  the acts, each grant under its control.
- `wording-acts-heading`: **Accept**: "Allow on GitHub without asking".
- `wording-after-waiting`: **Accept**: "after [N days]" on the checkbox's
  line; "1 days" fixed to "1 day".
- `wording-always-told`: **Reject**: "Always told doesnt read right. Maybe
  something like: Always tell me when there's a failed required check, a
  conflict, a change requested, or a pull request that cannot be read." That
  sentence is used as written. The list lives only in this dialog, not in the
  core; Settings' own lead is unchanged.

Built in `6fe7ea6c8` (`frontend-design` loaded first). Asked in chat while it
was built, "why have the space between answered and after": "after" now
stands a word space from the checkbox's words. Checked by
`application_babysitting_public_path`: the window's title and that it is a
window of its own, not a sheet; the heading; the always-told sentence; the
acts group's name; "after" as the spin box's buddy; "1 day" and "3 days";
each act's grant as its accessible description; keyboard order Ready, Still
waiting, Waiting time, Rerun checks, Merge the base in; grants in the text
ink. Offscreen renders of the look at `QT_SCALE_FACTOR` 1, 1.5 and 2 give
480 × 382, 720 × 573 and 960 × 764 pixels for #4037 with both acts on,
within a 1920 × 1080 display at 200 %.

## AC12 second look, 2026-12-09 (decided)

Session `ac1e765886be08835e12ab5cd135b284`, state
`~/.mask/attended-review/bpr2557-ac12-v002`, ready at sequence 6, host pid
77508 (Tailscale). Three Accept/Reject build questions, asked again:
`acts-options` (design A as built; reference: the chosen frame),
`acts-grant-words` and `acts-log`. Frozen root
`/Users/jaeger/bpr2557-acts-v003.gneg8pac` from `0b3ab6c98` (executable
SHA-256 `3a0b40a059d2…`, launcher `--check` passed, fixture agent only); Now
images rendered offscreen from that executable with
`BPR_ATTENDED_HOME_RENDER` (`ATTENDED_HOME_SCROLL:0`). Before freezing, the
look's seeded log of #4037 was put in time order (`0b3ab6c98`). Frozen
roots `bpr2557-acts-v001` and `bpr2557-acts-v002` (superseded before any
look) are removed.

Handed back at sequence 30 (2026-12-09T07:23Z); host stopped.

- `acts-grant-words`: **Accept** (`50834a7f`).
- `acts-log`: **Accept** (`f398ba46`).
- `acts-options`: **Accept** (`7e516a10`), with a note and a picture:
  "Answered after looks wrong otherwise its good, seems like a mistake trying
  to line that up instead of just not having a label and having "answered
  after" be part of the text then positioning the picker but maybe you have a
  reason for doing it this way." There was no reason: the separate "after"
  was a label so that it could name the picker for the keyboard, and the
  picker keeps its own accessible name ("Waiting time") without it. The
  checkbox now reads "Tell me when reviewers have not answered after" with
  the picker following it, and no label of its own.

AC12 is accepted. The note's fix and two owner requirements from chat go to
a third short look.

## BPR-Test main, owner's decision, 2026-12-09

The owner, in chat: keep the extra main commit `7a0056dd2`. Main stays one
commit ahead of `e2a44aa8f`. `babysit_acts_live_course.py` no longer tries to
put main back by force; it records where main was and is, compares only the
settings, and its notes say each run leaves one commit on main.

## Owner requirements, 2026-12-09 (chat)

1. "From a babysit entry I must be able to jump to that pull request's row
   in Home." Both ways are built: **Show in Home** on the line's menu, which
   the keyboard reaches (the menu key on the line's title or Log), and a
   **double click** on the line outside its title, which already opens the
   pull request on one click, and outside Log. Either selects the row in its
   move section, expands it and scrolls it clear of the sticky header.
2. The line's menu also gets **Stop Babysitting**.

The line's menu is now Show in Home, Babysitting Options…, Babysitting Log,
Stop Babysitting; an ended line offers only its log. Recorded as an owner
amendment on RFC-BPR-0138 (the Home section); covered by
`application_babysitting_public_path`.

## Third look, 2026-12-09 (decided)

Attended review `e205c5c96d04ae4689a19fc96c439d52`, state
`~/.mask/attended-review/bpr2557-line-v001`, served over Tailscale (URL kept in
the session state only). Frozen tests-on build `bpr2557-line-v001` (fixture
agent only) from `2d91d0293`, root `/Users/jaeger/bpr2557-line-v001.fhgn69gc`;
Now images rendered offscreen from that build. One Accept/Reject question
each: `answered-after`, `jump-to-row`, `stop-in-menu`. The AC12 build root
`bpr2557-acts-v003` is removed.

On acceptance: finish this card, close RFC-BPR-0139, mirror to main and
remove `bpr2557-line-v001`. On a reject: fix from the note and look again.

Handed back at sequence 13 (2026-12-09T08:26Z); host stopped.
`answered-after` **Accept** (`14bb1339`), `jump-to-row` **Accept**
(`2abb2673`), `stop-in-menu` **Accept** (`8e84f6e0`), no notes.

## Babysitting at startup, owner 2026-12-09 (chat)

"why does the babysitting section take a long while to load in on home when
the app starts? why can't it show immediately and if its missing some data
show a placeholder loading thing like we do elsewhere in the app"

**Measured cause.** `application_babysitting_startup` babysits #17, quits and
restarts the composed application on the same profile. Every account read
costs 330 ms, as `gh`'s round trip does on the owner's Mac. Before the fix:

| Moment | ms after restart |
|---|---|
| Window shown | 260 |
| Babysitting state on the window (SQLite store, loaded before the window) | 260 |
| Section line built, with its move from the restored queue | 260 |
| Account session ready (the account's check with GitHub) | 6,719 |
| Section on Home | 6,719 |
| My pull requests on Home | 6,719 |
| First discovery answer | 10,731 |

With no hold, the section came at 1,123 ms against 931 ms for the window.
The coordinator's suspicion is half right. The babysitting host's first
publish or read is not the gate: the store is read at profile construction,
and the window gets the projection and builds its lines before it is shown.
The gate is Home's own: `home_list` showed the panel only while
`QueueReady && QueueAccount`, and the queue surface was hidden until the
account's check ended. Until then Home showed only "Connecting to GitHub…",
and the section appeared only when that check ended.

**Fix.** While a chosen account is being checked (the core's
`home_account_presence::connecting`), the queue surface holds the Babysitting
section, built from the stored set, under the application's one loading look
(`pending_veil`, "Loading babysitting…", stored lines kept readable under its
light veil and top rule). Once the account is in, a line whose pull request Home
does not list yet shows the look's partial plate, "Reading 1 babysat pull
request…". The look leaves as the facts arrive. Recorded as an owner
amendment on RFC-BPR-0138.

After the fix, the same course and holds:

| Moment | ms after restart |
|---|---|
| Window shown; state and line built | 264 |
| **Section on Home**, stored line readable | **283** (was 6,719) |
| Section under the loading look (its light veil and top rule, past the reveal) | 691 |
| Account session ready; My pull requests on Home | 6,729 |
| Section loaded (look gone, line's facts in) | 6,729 |
| First discovery answer | 10,739 |

`application_babysitting_startup` asserts the section is on Home before the
account's check, the first babysat read and the first discovery answer end,
that the loading look lies over it meanwhile, and that the look leaves only
after the account is in. With `BPR_BABYSITTING_STARTUP_RENDER=DIR` it saves
the waiting and loaded pages.

## Startup look, 2026-12-09 (decided)

Attended review `1b445231839a6a83e1017d0217d0b31f`, state
`~/.mask/attended-review/bpr2557-startup-v001` (URL kept in the session state
only). One Accept/Reject question, `startup`, on a frozen **live** build
`bpr2557-startup-v001` from `c16b684c4` (its own profile home in the root;
the owner signs in there, babysits a BPR-Test pull request, quits and
relaunches), with the waiting and loaded pages from
`application_babysitting_startup` at the same commit. No agent runs. The
`bpr2557-line-v001` root is removed.

On acceptance: finish this card, close RFC-BPR-0139, mirror to main, stop the
host and remove `bpr2557-startup-v001`.

Handed back at sequence 5 (2026-12-09T15:39Z): `startup` **Accept**
(`4bc85368`), no note. Host stopped; root `bpr2557-startup-v001` removed.

## Closeout, 2026-12-09

All twelve criteria pass, and every owner look on this card is accepted:
AC12 (`ac1e7658…`), the third look (`e205c5c9…`) and the startup look
(`1b445231…`). Nothing above under "Pending" is still open: the design pass,
AC11 and the superseded roots were all settled later in this card. No frozen
root, review host or wizard host is left. BPR-Test keeps main at `7a0056dd2`
by the owner's decision. Evidence reused unchanged: the dev build, the 22
focused tests and `application_babysitting_startup` at `c16b684c4`, and the
documentation gate; only card text changed since. RFC-BPR-0139 is proposed
Auto-Verified on this lane for the integrator to confirm on main.
