---
schema: "implement-rfc.card.v1"
id: "BPR-2554"
title: "Verify and close RFC-BPR-0138"
status: "Done"
rfcs: ["RFC-BPR-0138"]
depends_on: ["BPR-2551", "BPR-2552", "BPR-2553"]
closeout_for: ["RFC-BPR-0138"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0004-close-babysit-a-pull-request-from-home.md","draft_title":"Close Babysit a pull request from Home"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"a6fe0a157","evidence":{"kind":"command","detail":"`application_babysitting_public_path`: Babysit and Stop Babysitting on the Home row menu and the Pull Request menu of my open pull request only, none on another author's; nothing sent but the babysat read; a ninth refused with the core's reason (there and in `core_babysitting`); the state round-trips `babysitting.sqlite3` (`sqlite_babysitting_store`). live `babysit_live_course.py` on BPR-Test #201 (2026-12-08, `a6fe0a157`): Babysit on the Home row of my pull request (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}},{"criterion":"AC02","outcome":"pass","revision":"1e023b49c","evidence":{"kind":"command","detail":"`ctest --preset core-only -R core_babysitting` (a test per table row, precedence, replay) (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}},{"criterion":"AC03","outcome":"pass","revision":"a58021b78","evidence":{"kind":"command","detail":"Core as before; the Home row path: `core_babysitting` `babysat_queue` and `babysat_item` tests (a babysat row's move from better facts, a row not babysat unchanged), applied by the window to every queue projection (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}},{"criterion":"AC04","outcome":"pass","revision":"a6fe0a157","evidence":{"kind":"command","detail":"`application_babysitting_public_path`: one notification titled \"#17 \" and the title, body \"build-linux failed · octo-org/review-repository\", activation opens #17, a standing failure posts nothing more; `application_babysitting_host` titles and bodies; `core_babysitting` six comments raise once. live `babysit_live_course.py` on BPR-Test #201 (2026-12-08, `a6fe0a157`): one raise for the failing required check titled \"#201 Babysit live course …\", one raise for a change request with three comments (\"4 comments from MikeMarcinTest\") (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}},{"criterion":"AC05","outcome":"pass","revision":"a6fe0a157","evidence":{"kind":"command","detail":"[[BPR-2552]]'s host and read tests (one batched request per account per cycle, the rate floor, Pause). live `babysit_live_course.py` on BPR-Test #201 (2026-12-08, `a6fe0a157`): reads 303, 303 and 301 s apart with nothing running; the floor and paused sentences on the section in `application_babysitting_public_path` (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}},{"criterion":"AC06","outcome":"pass","revision":"d1572d611","evidence":{"kind":"command","detail":"`application_babysitting_host` `test_catch_up_after_the_application_was_not_running` ([[BPR-2552]]) (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}},{"criterion":"AC07","outcome":"pass","revision":"afa0dda91","evidence":{"kind":"command","detail":"`application_babysitting_host` `test_merge_ends_once_and_the_log_is_kept`, `core_babysitting` ended rows and pruning at 14 days, `sqlite_babysitting_store` ([[BPR-2552]]); the ended line on the section in the attended look (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}},{"criterion":"AC08","outcome":"pass","revision":"9593c609e","evidence":{"kind":"command","detail":"`application_babysitting_public_path`: Log from the section opens the log newest first with the raise at the top and clears the unseen mark; the log is a Time and Message table (D18) whose last-look row spans both columns (asserted there and on `babysitting_log_dialog` directly); entries are the core's words only (names, logins, counts, short ids); `core_babysitting` caps the log at 200; the owner accepted the table with its last-look line at the AC10 re-look (session `3657b991…`, `b883a42e`) (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}},{"criterion":"AC09","outcome":"pass","revision":"a6fe0a157","evidence":{"kind":"command","detail":"`application_babysitting_public_path`: #17 keeps its section with the Babysitting chip and no other row has one; the Babysitting panel lists exactly the babysat pull requests, its line giving Home's move and the newest entry, marked while unseen, and Log opens its log. live `babysit_live_course.py` on BPR-Test #201 (2026-12-08, `a6fe0a157`): the section's line follows each raise (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}},{"criterion":"AC10","outcome":"pass","revision":"c24a130bb","evidence":{"kind":"observation","detail":"Attended reviews on frozen tests-on builds with the fixture agent, one question per criterion: the section's form (Lines) and the chip in the layout round (`af4ba751…`); the label (`b8d9a354`) and the section as built (`a3707a13`) in session `3851f486…`; the log table (`b883a42e`) in `3657b991…`; the controls, after rejections that moved Pause off the menus (D17), onto the header line (D19) and into one bordered button filled while paused (D20), accepted in `67b02baf…` (`630b4a7e`) on `c24a130bb`; `application_babysitting_public_path` and the Home and button-face tests, 22/22 at `52c4a192a` (closeout re-run at 52c4a192a, code of c24a130bb: documentation gate and the 22 focused babysitting and Home tests pass)."}}]
---

# BPR-2554: Verify and close RFC-BPR-0138

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0138](../../rfcs/RFC-BPR-0138-babysit-a-pull-request-from-home.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC05`, `AC06`, `AC07`, `AC08`, `AC09`, `AC10`.

Acceptance assessment for babysitting's watch, decision, raises, log and Home surface.

## Intended verification

Judge every criterion on the composed application, and once against a real authored pull request on `MikeMarcin/BPR-Test` with the test account as the reviewer: a failing required check, a review round and an approval, each raised or kept quiet as the table says.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).

## Closeout checklist

RFC base: `1469e64e152b56018158513599ce24921b7406b2`.

| Criterion | Check | Result | Producing commit |
|---|---|---|---|
| **AC01:** Babysit and Stop babysitting are on the Home row menu and the Pull Request menu of an open pull request I authored and on no other; starting sends nothing to GitHub and starts no agent; the state survives a restart; and a ninth babysat pull request is refused with the reason. | `application_babysitting_public_path`: Babysit and Stop Babysitting on the Home row menu and the Pull Request menu of my open pull request only, none on another author's; nothing sent but the babysat read; a ninth refused with the core's reason (there and in `core_babysitting`); the state round-trips `babysitting.sqlite3` (`sqlite_babysitting_store`). live `babysit_live_course.py` on BPR-Test #201 (2026-12-08, `a6fe0a157`): Babysit on the Home row of my pull request | Pass | `a58021b78`, `a6fe0a157` |
| **AC02:** For each row of the decision table, a fixture with exactly those remembered and observed facts yields that decision from the core with no clock, request or Qt, and replaying the same observations yields the same decisions. | `ctest --preset core-only -R core_babysitting` (a test per table row, precedence, replay) | Pass ([[BPR-2551]]) | `1e023b49c` |
| **AC03:** A failed check that is not required, and a required check that also fails on the base branch's head, leave a babysat row's move unchanged and raise nothing, while the same facts on a pull request that is not babysat still read Failing; with requirements unknown, every failed check raises. | Core as before; the Home row path: `core_babysitting` `babysat_queue` and `babysat_item` tests (a babysat row's move from better facts, a row not babysat unchanged), applied by the window to every queue projection | Pass | `1e023b49c`, `a58021b78` |
| **AC04:** A raise produces one notification titled by the pull request's number and title, without source or comment text, whose activation opens that pull request; the same standing reason does not notify again; and six comments in one round raise once. *(Amended 2026-12-08 by the owner; was "one notification in the Babysat pull requests category".)* | `application_babysitting_public_path`: one notification titled "#17 " and the title, body "build-linux failed · octo-org/review-repository", activation opens #17, a standing failure posts nothing more; `application_babysitting_host` titles and bodies; `core_babysitting` six comments raise once. live `babysit_live_course.py` on BPR-Test #201 (2026-12-08, `a6fe0a157`): one raise for the failing required check titled "#201 Babysit live course …", one raise for a change request with three comments ("4 comments from MikeMarcinTest") | Pass | `6c19bf56c`, `a58021b78`, `a6fe0a157` |
| **AC05:** With several babysat pull requests the host sends one batched request per account per cycle, at 60 seconds while a check runs and 300 seconds otherwise; with the remaining rate limit under 500 it sends none until reset and the row says so; and Pause babysitting stops every babysat read. | [[BPR-2552]]'s host and read tests (one batched request per account per cycle, the rate floor, Pause). live `babysit_live_course.py` on BPR-Test #201 (2026-12-08, `a6fe0a157`): reads 303, 303 and 301 s apart with nothing running; the floor and paused sentences on the section in `application_babysitting_public_path` | Pass | `6c19bf56c`, `a6fe0a157` |
| **AC06:** After the application was not running while a check failed and a review arrived, the first read raises each once and the log says how long nothing was watched. | `application_babysitting_host` `test_catch_up_after_the_application_was_not_running` ([[BPR-2552]]) | Pass | `d1572d611` |
| **AC07:** A merged or closed pull request stops being babysat, a merge is said once, and its log remains readable for 14 days. | `application_babysitting_host` `test_merge_ends_once_and_the_log_is_kept`, `core_babysitting` ended rows and pruning at 14 days, `sqlite_babysitting_store` ([[BPR-2552]]); the ended line on the section in the attended look | Pass | `afa0dda91` |
| **AC08:** The activity log lists observations, quiet notes and raises newest first with a line at my last look, holds no source or comment text, and never exceeds 200 entries. | `application_babysitting_public_path`: Log from the section opens the log newest first with the raise at the top and clears the unseen mark; the log is a Time and Message table (D18) whose last-look row spans both columns (asserted there and on `babysitting_log_dialog` directly); entries are the core's words only (names, logins, counts, short ids); `core_babysitting` caps the log at 200; the owner accepted the table with its last-look line at the AC10 re-look (session `3657b991…`, `b883a42e`) | Pass | `a58021b78`, `6340b7a27`, `9593c609e` |
| **AC09:** A babysat row keeps its section and RFC-BPR-0098 order and carries the Babysitting chip, and also appears in Home's Babysitting section, whose line gives its move and its newest log entry, marked while I have not seen it, and whose Log opens its activity log; the section lists exactly the babysat pull requests, and those that ended by themselves while their log is kept. *(Amended 2026-12-08 by the owner; was "A babysat row keeps its section and RFC-BPR-0098 order, carries the mark, and its sentence gives the newest entry I have not seen; the Babysat filter shows exactly the babysat rows.")* | `application_babysitting_public_path`: #17 keeps its section with the Babysitting chip and no other row has one; the Babysitting panel lists exactly the babysat pull requests, its line giving Home's move and the newest entry, marked while unseen, and Log opens its log. live `babysit_live_course.py` on BPR-Test #201 (2026-12-08, `a6fe0a157`): the section's line follows each raise | Pass | `a58021b78`, `a6fe0a157` |
| **AC10:** On a frozen build serving authored pull requests of which some are babysat, with a log that holds quiet notes and raises, the owner accepts the controls, the Babysitting section and its form, the row's chip, the log and the label. *(Amended 2026-12-08: "the row" became the section and the chip.)* | Attended reviews on frozen tests-on builds with the fixture agent, one question per criterion: the section's form (Lines) and the chip in the layout round (`af4ba751…`); the label (`b8d9a354`) and the section as built (`a3707a13`) in session `3851f486…`; the log table (`b883a42e`) in `3657b991…`; the controls, after rejections that moved Pause off the menus (D17), onto the header line (D19) and into one bordered button filled while paused (D20), accepted in `67b02baf…` (`630b4a7e`) on `c24a130bb`; `application_babysitting_public_path` and the Home and button-face tests, 22/22 at `52c4a192a` | Pass | `a6fe0a157`, `6340b7a27`, `e308086dc`, `c24a130bb` |

## Milestone checkpoint: watch-and-raise (2026-12-07, third owner)

Run `babysit-pr-v1-r1`, mandate `2026-12-07-import-mandate`, strategy
coordinator-implementer (recipe 2, `sha256:156a60db…`). Lane
`claude/rfc-implementation-amendments-d304ae`; rebound with
`milestone_checkpoint.py bind` (segment `watch-and-raise-3`), discovery
pinned to `docs/rfcs/plans/babysit-pr-v1/milestone-plan.json` because other
live plans fail the installed helper; obligation fingerprint
`sha256:afa713fc00a492a77ee319cb41c19b5ea88829a4563094b2df7b46ffa8d0696e`
(four cards, five exits).

- Done: [[BPR-2551]] (`1e023b49c`), [[BPR-2552]] (finished `1e1c2cd79`;
  composed course and fixture answer `6c19bf56c`). Mirrored to `main` as
  `bfa21bd75`.
- In Progress: [[BPR-2553]], claimed `5e2a0bff0` (mirrored `bfa21bd75`).
- Backlog: this card.

### BPR-2553 design round (waiting on the owner)

`frontend-design` loaded for it. Attended session
`acf2f03d91882b081712b094a20fa813`, fresh state
`~/.mask/attended-review/bpr2553-babysit-design-v001` (legacy mode, served
by `serve --tailscale`, private URL kept in the session state only), event
cursor 18 at preparation. Candidate material (standalone HTML on the
accepted Home mock's tokens, its generator and light/dark headless renders)
in `~/.mask/attended-review/bpr2553-babysit-design-v001-media`; nothing is
copied into `docs/design/` until accepted. Six questions, revision
`bpr2553-design-v001`:

- `babysit-mark`: M1 eye beside the time (dot while unseen), M2 Babysitting
  chip, M3 bell before the move word.
- `babysit-sentence`: S1 entry in plain ink then the move's sentence, S2
  entry with its age and a raise in the row's tone.
- `babysit-log`: L1 popover from the mark, L2 Home's side column.
- `babysit-first-read-quiet`: Accept/Reject, the first read after Babysit
  raises nothing.
- `babysit-start-waits-a-cycle`: Accept/Reject, Babysit only schedules the
  next cycle (up to 60 s).
- `babysit-category-as-title`: Accept/Reject, "Babysat pull requests" as a
  title prefix (no tray category).

### BPR-2553 built so far

Not blocked on the answers: `application::babysitting_projection` and
`babysitting_intent` (`bpr/application/babysitting_projection.hpp`),
`babysitting_host::apply` and `projection`; the window's Babysit / Stop
Babysitting on the Home row menu (beside Ignore, only on an open pull
request I authored or a babysat one), Pause Babysitting (checked while
paused, shown while anything is babysat), Babysit beside Follow in the Pull
Request menu and the desktop bar; a refused Babysit says the core's reason in
the status bar; opening a babysat pull request counts as looking; the
profile presents babysitting to every window. Composed course
`application_babysitting_public_path` drives them (`2a123459e`; focused
ctest 8/8, tidy and `DOCUMENTATION_OK`).

Remaining for BPR-2553, blocked on the answers: the mark, the row sentence
(and the rate-floor and paused wording on Home), the log surface with its
last-look line; then the Babysat filter and the My pull requests header
count, Babysitting Options… and the Settings defaults, the better-facts move
on the Home row (AC03's Home path), and the AC10 frozen tests-on look
(fixture with babysat rows and a log of quiet notes and raises, one question
per criterion including the label).

### State at 2026-12-08 (waiting only on the owner's AC10 look)

- [[BPR-2553]]: built and verified (`a58021b78`, `a6fe0a157`); the layout
  round (session `af4ba751b514c82a8f7199b512d1d9ea`) chose Lines and
  accepted the chip, host stopped.
- AC10 look: session `3851f486ae1a854760c57a49f537e1af`, state
  `~/.mask/attended-review/bpr2553-ac10-v001`, ready at sequence 12, host
  pid 26171 (Tailscale). Four Accept/Reject build questions, only what the
  layout round did not judge: `babysit-controls`, `babysit-section-built`,
  `babysit-log` (with the last-look line AC08 leaves to it) and
  `babysit-label`. Frozen root `/Users/jaeger/bpr2553-ac10-v001.ank9hj7r`
  from `a6fe0a157` (executable SHA-256 `eace469b00cb…`, launcher `--check`
  passed, fixture agent only); Now images captured offscreen from it.
- Live course: `tests/end_to_end/babysit_live_course.py` on BPR-Test #201
  passed with no problems (rate remaining 4542); #200 (a first run stopped
  before Babysit) and #201 are closed and their branches deleted.
- Pre-existing core-only failures, independent of this milestone:
  `contained_temporary_usage_contract`, `msvc_secure_crt_contract`,
  `qualification_case_inventory_contract`.

- AC10: every item accepted. The first look (`3851f486…`) accepted the
  label and the section and rejected the controls and the log; the re-look
  (`3657b991…`) accepted the log table and rejected Pause on a row of its
  own; the third look (`f5ef4f16…`) was rejected in chat (D20); the fourth
  (`67b02baf…`, 2026-12-08T22:14Z) accepted one bordered Pause filled while
  paused (`630b4a7e`). Every session's host is stopped and every frozen root
  removed. The section's style sheets and its Log buttons were brought under
  the Qt adapter's rules before closing.

### Closed 2026-12-08

All ten criteria pass. Final verification at `52c4a192a` (code of
`c24a130bb`): the documentation gate, and `ctest --preset dev -R
'babysit|qt_home|qt_workbench_home|home_filter|home_next_move|github_babysat|qt_button_faces'`,
22/22. [[BPR-2553]] is Done. RFC-BPR-0138 is proposed Auto-Verified on this
lane; the integrator confirms it on `main` at integration.

### Confirmed on main 2026-12-08

The integrator rebased the lane onto `main` (`8e195a8cb`) and fast-forwarded
`main` to `d1d426bac`; RFC-BPR-0138 is confirmed Auto-Verified there. The
rebase kept both main's freshness read ([[BPR-2316]]) and the babysat read in
the read contract (28 compiled reads), and both Mark New Commits Seen and the
babysitting actions on Home's row menu; `coding-tidy` asked the babysat query
builder to append rather than concatenate (`d1d426bac`, same bytes). At
`d1d426bac`: `cmake --build --preset dev`, the documentation gate and its
tests, format on the lane's C++ files, tidy on the hand-merged files, and
`ctest --preset dev -R
'babysit|babysat|qt_home|qt_workbench_home|home_filter|home_next_move|qt_button_faces|github_|gh_cli_transport|native_https_anonymous|check_failure|architecture|qt_composed_home|sqlite_babysitting|qt_workbench_window|command_correctness|workbench_case'`,
84/84 (three wide-scale variants are registered disabled).
