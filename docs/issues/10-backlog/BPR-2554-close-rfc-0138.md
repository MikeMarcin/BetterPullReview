---
schema: "implement-rfc.card.v1"
id: "BPR-2554"
title: "Verify and close RFC-BPR-0138"
status: "Backlog"
rfcs: ["RFC-BPR-0138"]
depends_on: ["BPR-2551", "BPR-2552", "BPR-2553"]
closeout_for: ["RFC-BPR-0138"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC05","AC06","AC07","AC08","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0004-close-babysit-a-pull-request-from-home.md","draft_title":"Close Babysit a pull request from Home"}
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
| **AC01:** Babysit and Stop babysitting are on the Home row menu and the Pull Request menu of an open pull request I authored and on no other; starting sends nothing to GitHub and starts no agent; the state survives a restart; and a ninth babysat pull request is refused with the reason. | Pending | Pending | Not implemented |
| **AC02:** For each row of the decision table, a fixture with exactly those remembered and observed facts yields that decision from the core with no clock, request or Qt, and replaying the same observations yields the same decisions. | `ctest --preset core-only -R core_babysitting` (a test per table row, precedence, replay) | Pass ([[BPR-2551]]) | `1e023b49c` |
| **AC03:** A failed check that is not required, and a required check that also fails on the base branch's head, leave a babysat row's move unchanged and raise nothing, while the same facts on a pull request that is not babysat still read Failing; with requirements unknown, every failed check raises. | `core_babysitting` test_better_facts_for_the_next_move and the quiet-failure tests | Pass in core ([[BPR-2551]]); the Home row path is [[BPR-2553]]\'s | `1e023b49c` |
| **AC04:** A raise produces one notification in the Babysat pull requests category without source or comment text, whose activation opens that pull request; the same standing reason does not notify again; and six comments in one round raise once. | Pending | Pending | Not implemented |
| **AC05:** With several babysat pull requests the host sends one batched request per account per cycle, at 60 seconds while a check runs and 300 seconds otherwise; with the remaining rate limit under 500 it sends none until reset and the row says so; and Pause babysitting stops every babysat read. | Pending | Pending | Not implemented |
| **AC06:** After the application was not running while a check failed and a review arrived, the first read raises each once and the log says how long nothing was watched. | Pending | Pending | Not implemented |
| **AC07:** A merged or closed pull request stops being babysat, a merge is said once, and its log remains readable for 14 days. | Pending | Pending | Not implemented |
| **AC08:** The activity log lists observations, quiet notes and raises newest first with a line at my last look, holds no source or comment text, and never exceeds 200 entries. | Pending | Pending | Not implemented |
| **AC09:** A babysat row keeps its section and RFC-BPR-0098 order, carries the mark, and its sentence gives the newest entry I have not seen; the Babysat filter shows exactly the babysat rows. | Pending | Pending | Not implemented |
| **AC10:** On a frozen build serving authored pull requests of which some are babysat, with a log that holds quiet notes and raises, the owner accepts the controls, the row, the log and the label. | Pending | Pending | Not implemented |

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

### Still pending

- AC10 and this card's live BPR-Test course.
- Pre-existing core-only failures, independent of this milestone:
  `contained_temporary_usage_contract`, `msvc_secure_crt_contract`,
  `qualification_case_inventory_contract`.

Next action: when the session hands back, read `status --after 18`, record
the verdicts on BPR-2553, build the chosen surfaces, then close out.
