---
schema: "implement-rfc.card.v1"
id: "BPR-2559"
title: "The automatic Seen on Home and in the review"
status: "Done"
rfcs: ["RFC-BPR-0140"]
depends_on: ["BPR-2552", "BPR-2553", "BPR-2558"]
metadata: {"criteria":["AC01","AC06","AC07","AC08","AC09"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0009-automatic-seen-on-home-and-in-the-review.md"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"7b67279a8","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_babysitting_reviewed|application_babysitting_host|application_babysitting_public_path)$'","detail":"Babysit is offered on a pull request I authored or reviewed and not on one I did neither (the core refuses and says which may be); the setting is off by default; with it off a submitted review starts nothing, with it on it babysits the pull request as reviewed, once. The review submission's publication observer calls babysitting_host::reviewed and records my returning point (88911b6a7). The live submitted review is BPR-2560's course. macOS."}},{"criterion":"AC06","outcome":"pass","revision":"7417b5d1a","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_babysitting_reviewed|application_babysat_update_reasons_public_path)$'","detail":"With every changed file uninteresting the core marks the new head Seen for me, remembers it with its automatic Seen, the row says why and that it was automatic, and Show as new restores the Seen named before; composed (#32 of babysat-update-v1), the row is Seen at the update's head with no press and the queue's Seen intent alone is applied, so no comment is read. Owner accepted p12-automatic-seen (session 4d4a4ad2b4208634fb311d897f186110). macOS."}},{"criterion":"AC07","outcome":"pass","revision":"7417b5d1a","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_babysitting_reviewed|application_babysat_update_public_path|application_babysat_update_reasons_public_path)$'","detail":"With some files interesting the row stays in Needs me and says '1 of 5 changed files are new to you'; the update is classified when the head moves, through the review window's clone, before any file is presented; opened, render.cpp keeps Accepted with babysitting's origin and keys.cpp is new. macOS."}},{"criterion":"AC08","outcome":"pass","revision":"7b67279a8","evidence":{"kind":"command","command":"ctest --preset dev -R '^(core_babysitting_reviewed|github_mutation_contract|application_babysat_update_public_path)$'","detail":"A dismissed approval and a request again keep the row in Needs me although every file is uninteresting; the reader is a read host and the decision applies only the local queue Seen intent (no GitHub write on any path); a pull request that is not babysat carries no receipt (babysat_carry_reason is empty), so it reopens file by file as before. macOS."}},{"criterion":"AC09","outcome":"pass","revision":"df1fa9891","evidence":{"kind":"observation","detail":"Owner accepted ac09-surface, p10-four-reasons and p12-automatic-seen in attended session 4d4a4ad2b4208634fb311d897f186110 (frozen from 7417b5d1a, fixture agent only); p13-setting was rejected for the Settings page's look only, fixed in df1fa9891 and accepted as settings-home-queue in session f38c0423c0a434ad53cc662480e5f825 (decision bd43bf9a, no note)."}}]
---

# The automatic Seen on Home and in the review

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0140](../../rfcs/RFC-BPR-0140-an-uninteresting-update-is-marked-seen-for-me.md), criteria `AC01`, `AC06`, `AC07`, `AC08`, `AC09`.

Babysit on a reviewed pull request and the setting that babysits every pull request I review; the background read of the two heads into the existing Git cache when a babysat reviewed pull request's head moves; the classification of every file then, not on presentation; the automatic Seen for commits only, which never marks a comment read; the row's sentences for all-uninteresting, some-interesting, a dismissed approval and a new request; Show as new on the row; the origin shown on a carried file. Establish, do not assume: whether the row's Seen and the comments' read marks can be separated in the existing state, since today's Seen marks both. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Host tests for the background read and its bounds. Qt tests through the composed window for the row and the review's progress. The owner's look (AC09) is an attended review on a frozen tests-on build whose fixture serves a reviewed, babysat pull request with an update that merges the base and changes one file.

## Progress

Established: the row's Seen and the comments' read marks are separate
state. `queue_seen_intent` sets only `queue_item_facts::SeenHead`; the
window's Seen dispatch reads the comments afterwards
(`read_conversations_seen`, [[BPR-2476]]). An automatic Seen applies the
intent alone and reads no comment.

Done on the lane (first slice): core `babysat_role` (authored, reviewed),
`babysit_offered`, `babysit_on_review` and the setting
`babysitting_state::BabysitReviewed` (off); a reviewed pull request raises
only Not watched and acts on nothing; `babysat_updates_due`,
`decide_babysat_update` (Seen only when every changed file is uninteresting
and Seen is mine to say, never on a dismissed approval or a new request),
`show_babysat_update_as_new`, `babysat_update_note` (the row's sentences)
with one log entry each; the SQLite babysitting store keeps the role, the
update and the setting in their own tables; the host's `reviewed`,
`set_babysit_reviewed`, `updates_due`, `decide_update` and `show_as_new`;
the queue host's `unsee`; Qt offers Babysit on a reviewed row, says the
update on the row, offers Show as New on a row babysitting marked seen, and
Settings has "Babysit every pull request I review".

Second slice (2026-12-09):

- AC01 hook. A published review (the review submission's publication
  observer, the same moment its reread takes the row out of Needs me)
  calls `babysitting_host::reviewed` and records my returning point
  (`returning`: the accepted head and its merge base). A Seen I press
  records it too.
- The background reader (`babysat_update_reader`, profile-owned). It is a
  `github_window_read_host` under the profile's accepted session, whose
  handoff binds smart Git exactly as a window's does, handed to an
  `epoch_application_host` on the profile's epoch actors and catalogs (as
  the review agent runtime's). The catalog gives the repository one cache
  scope and the Git cache keeps one clone per scope
  (`<data>/repositories/v1/<scope>.git`), so the reader fetches into the
  review window's clone. `application_babysat_update_public_path`
  compares the two scopes and checks the directory. The reader reads both
  ends (returning head against its merge base, new head against its merge
  base) through `resolve_returning_change` and classifies off the
  decision lane. An all-uninteresting update applies `queue_seen_intent`
  alone, with no comment read.
- AC07. The update keeps each changed uninteresting file and its reason.
  The window passes that reason on the file's material observation, so
  the ledger host carries the receipt with `carry_babysat` durably. The
  review's Private progress shows "Carried by babysitting: <why>." and
  offers Show as new on a carried file.

Third slice (2026-12-09):

- The reader supplies all four reasons' inputs: the new head's
  `.gitattributes` through the review's own `resolve_generated_attributes`
  (same clone), my generated marks and exclusions from the window's review
  ledger on its ledger lane, decided by `decide_generated_files` (set
  aside means generated), and the product's one set of diff options.
- The babysat update fixture (`scripts/build_returning_review_fixture.py`,
  `tests/fixtures/github/pull-requests/babysat-update-v1`): #31's update
  merges the base in and changes one file anew, with a file uninteresting
  for each reason; #32's update is all uninteresting. The base GitHub
  records moves to the base branch's tip at the update
  (`NextPushBaseOid`). Home finds each as assigned to me, my approval
  standing on an earlier commit (Changed since my review), at the update's
  head. `application_babysat_update_reasons_public_path` runs both over
  both phases: the four reasons, the carried receipt on the opened review,
  and #32's row Seen with no press.
- Found on the way: a babysat update decided before Home lists the pull
  request has no row to mark Seen and is not decided again for that head.
  The course and the look refresh Home first; whether babysitting should
  wait for the row is left to the closeout (BPR-2560).
- The AC09 look: `--attended-babysat-update` makes the reviewer's marks on
  the first head offscreen and opens the update on Home; the freeze tool's
  `--prepared LINE` runs that first start before every launch.

AC09 look (2026-12-09): attended-review session
`4d4a4ad2b4208634fb311d897f186110`, state
`~/.mask/attended-review-runs/bpr-babysat-ac09-20261209`, frozen root
`~/bpr-babysat-ac09.z0xm670i` from `7417b5d1a` (removed). Handed back: the
surface, P10 (the four reasons) and P12 (the automatic Seen) Accepted; P13
Rejected for the Settings page only, off by default accepted: "Ewww why are
those checkmarks misaligned. And it needs the same section headers styling
as the other tabs like Review".

The P13 fix (`df1fa9891`): every Home & queue section is Review's card
(`detail::make_settings_card`), Queue defaults' Reset in its header; the
Babysitting card is the Qt adapter's `babysitting_settings_card`, adopted
under the page's sentence. The misalignment was partly older: the form's
two check boxes already stood apart (macOS's layout-item inset differs in a
row beside a spin box); the added third stood apart again. All three are
laid out by their widget rects now. Follow-up look: session `f38c0423c0a434ad53cc662480e5f825`, state
`~/.mask/attended-review-runs/bpr-babysat-settings-20261209`, frozen root
`~/bpr-babysat-settings.bq9kta3y` from `df1fa9891` (removed), one
Accept/Reject question on the corrected page: **Accept** (2026-12-10,
decision `bd43bf9a`, no note). Host stopped.

Done. The early-read gap (an update read before Home's row is at its head)
and the live course on BPR-Test are BPR-2560's.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
