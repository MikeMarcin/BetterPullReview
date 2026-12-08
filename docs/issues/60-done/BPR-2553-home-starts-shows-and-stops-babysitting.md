---
schema: "implement-rfc.card.v1"
id: "BPR-2553"
title: "Home starts, shows and stops babysitting"
status: "Done"
rfcs: ["RFC-BPR-0138"]
depends_on: ["BPR-2551", "BPR-2552"]
metadata: {"criteria":["AC01","AC08","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0003-home-starts-shows-and-stops-babysitting.md"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"c24a130bb","evidence":{"kind":"command","detail":"ctest --preset dev -R application_babysitting_public_path at 52c4a192a (code of c24a130bb), 22/22 with the Home and button-face tests: Babysit and Stop Babysitting on the Home row menu and the Pull Request menu of my open pull request only, none on another author's; starting sends nothing but the babysat read; a ninth is refused with the core's reason; the state round-trips (sqlite_babysitting_store). Live: babysit_live_course.py on BPR-Test #201 (a6fe0a157) babysat from the Home row."}},{"criterion":"AC08","outcome":"pass","revision":"c24a130bb","evidence":{"kind":"observation","detail":"application_babysitting_public_path: Log from the section opens a two-column Time/Message table newest first with the raise at the top, the last-look row spanning both columns, and clears the unseen mark; core words only; core_babysitting caps the log at 200. The owner accepted the log table at the AC10 re-look (session 3657b991, decision b883a42e), which judged the last-look line."}},{"criterion":"AC09","outcome":"pass","revision":"c24a130bb","evidence":{"kind":"command","detail":"application_babysitting_public_path: the babysat row keeps its section with the Babysitting chip and no other row has one; the Babysitting panel lists exactly the babysat pull requests and those ended by themselves while their log is kept, each line giving Home's move and the newest entry, marked while unseen, and Log opens its log. Live course on BPR-Test #201 followed each raise on the section's line."}},{"criterion":"AC10","outcome":"pass","revision":"c24a130bb","evidence":{"kind":"observation","detail":"Owner accepted every AC10 item on frozen tests-on builds with the fixture agent: Lines form and chip (layout round af4ba751), label b8d9a354 and section as built a3707a13 (session 3851f486), log table b883a42e (session 3657b991), and the one bordered Pause filled while paused 630b4a7e (session 67b02baf, frozen c24a130bb). Rejected rounds and their fixes are D17 to D20."}}]
---

# Home starts, shows and stops babysitting

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0138](../../rfcs/RFC-BPR-0138-babysit-a-pull-request-from-home.md), criteria `AC01`, `AC08`, `AC09`, `AC10`.

Qt adapter. Babysit and Stop babysitting on the Home row menu and the Pull Request menu; the refusal of a ninth; the row's mark and sentence; the activity log opened from the mark, with the line at my last look; the Babysat filter and the header count; Babysitting options… with the raises it offers and the waiting time; the Settings defaults; and Home's paused state. A design round comes first: candidates for the mark, the row and the log, judged by the owner before the Qt work. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

### Owner amendment, 2026-12-08

The design round (session `acf2f03d91882b081712b094a20fa813`, state
`~/.mask/attended-review/bpr2553-babysit-design-v001`, handed back at
sequence 57) and the owner's chat answers changed this card's scope. Verdicts:

- `babysit-category-as-title`: **Reject**. "Drop the \"Babysat pull
  requests:\" prefix." Title "#17 Fix the cache key on Windows", body
  "build-linux failed · octo-org/review-repository".
- `babysit-first-read-quiet`: **Accept**.
- `babysit-start-waits-a-cycle`: **Reject**, "Read it immediately."
- `babysit-mark` and `babysit-log`: **Reject**, "Why not just a category on
  home?"; in chat: "Yes, a section", "They don't have to leave their
  sections though", "You can even design a compact form for babysit section"
  and "Should probably give the main cards a babysit chip as well."
- `babysit-sentence`: unanswered; moot under the section (D16).

Scope as amended (RFC-BPR-0138 AC09 and AC10 amended, D12 to D16): a
Babysitting section first on Home in a compact form of its own, a line per
babysat pull request with its move, newest entry, unseen dot and Log; each
babysat row keeps its section with a Babysitting chip; Babysitting Log and
Babysitting Options… on the row menu; Settings defaults on Home & queue;
Babysit reads at once; no Babysat filter and no My pull requests header
count. Replaced scope, kept: "the row's mark and sentence; the activity log
opened from the mark ...; the Babysat filter and the header count".

### Layout round, 2026-12-08 (decided)

Session `af4ba751b514c82a8f7199b512d1d9ea`, state
`~/.mask/attended-review/bpr2553-layout-v001`, handed back at sequence 11
(2026-12-08T08:34Z); host stopped. Mockups:
`~/.mask/attended-review/bpr2553-ac10-v001-media/babysitting-section.html`.

- `babysit-section-form`: **Lines** ("one line each, with move, newest
  entry, age and Log"), decision `cfc50e8a`, fingerprint `328118b4f4a6…`.
- `babysit-row-chip`: **Accept**, decision `e104ec16`, fingerprint
  `d4666d0d732f…`.

In chat: "go build it". The working build already draws Lines and the chip;
AC10's look asks only what these did not judge: the controls, the section as
built, the log and the label.

### AC10 look, 2026-12-08 (decided)

Session `3851f486ae1a854760c57a49f537e1af`, state
`~/.mask/attended-review/bpr2553-ac10-v001`, handed back at sequence 43
(2026-12-08T17:15Z); host stopped, frozen root of `a6fe0a157` removed.

- `babysit-label`: **Accept** (`b8d9a354`).
- `babysit-section-built`: **Accept** (`a3707a13`). Accepted as built:
  the section's move is Home's, so after a raise it reads what Home last
  read until Home refreshes (the live course's line said Blocked beside
  "bpr-required-check failed").
- `babysit-controls`: **Reject** (`097a42e8`): "Pause babysitting should be
  on the the section on home, it's very confusing as a context menu option
  on a PR because it reads the same as stop." Pause and Resume Babysitting
  moved to the section (D17).
- `babysit-log`: **Reject** (`66f91da6`): "I would like it to be a table
  with columns for the timestamp and messages". The log is a Time and
  Message table, the last-look line spanning both (D18).

The two rejected items are asked again on a new freeze.

### AC10 re-look, 2026-12-08 (decided)

Fixed in `6340b7a27` (Pause on the section, the log table) and `9593c609e`
(the log opens with the keyboard on Close: the first frozen render drew a
focus frame on the table's first cell). Session
`3657b991abd0cd4c5279dc5723e35b61`, state
`~/.mask/attended-review/bpr2553-ac10-v002`, ready at sequence 6, host pid
9866 (Tailscale). Two Accept/Reject build questions:
`babysit-pause-on-section` and `babysit-log-table`. Frozen root
`/Users/jaeger/bpr2553-ac10-v003.cdkqk6ks` from `9593c609e` (executable
SHA-256 `105b363f5712…`, launcher `--check` passed, fixture agent only);
Now images captured offscreen from it. The intermediate freeze of
`6340b7a27` was removed before the session opened.

Handed back at sequence 17 (2026-12-08T19:54Z); host stopped, frozen root
removed.

- `babysit-log-table`: **Accept** (`b883a42e`).
- `babysit-pause-on-section`: **Reject** (`6014ac16`): "Make it a button on
  the section header to save space." The frozen build had put Pause on a row
  of its own above the lines, under the header, with the paused sentence
  beside it. Pause or Resume now stands on the Babysitting panel's header
  line, at its right, and paused the header says Paused beside Resume; no
  sentence about pausing takes a row, and the header is no taller for it
  (D19). The panel gained a header control (`home_panel::set_header_action`)
  for it. The same round's render showed a replaced line drawn under its
  successor for a frame; the section now hides a line it replaces at once.

### AC10 third look, 2026-12-08 (decided)

Fixed in `e308086dc`. Session `f5ef4f16ddf88235c5777be04ce297bf`, state
`~/.mask/attended-review/bpr2553-ac10-v003`, ready at sequence 3, host pid
14239 (Tailscale). One Accept/Reject build question,
`babysit-pause-in-header`. Frozen root
`/Users/jaeger/bpr2553-ac10-v004.lpd4sa0l` from `e308086dc` (executable
SHA-256 `5adae36d11a0…`, launcher `--check` passed, fixture agent only);
Now images (the panel, the panel paused, Home paused) captured offscreen
from it.

Decided in chat before the session handed back, so the session holds no
decision; its host is stopped and its root removed. `babysit-pause-in-header`:
**Reject**: "I think it can be a single button, can use fill color and label
to denote pause resume. Give it an actual button border." Pause is now one
raised, bordered `quiet_tool_button` (auto-raise off); paused, it reads
Resume and its face is filled with the palette's Highlight
(`quiet_tool_button::set_accented`), and the header's separate Paused word
is gone (D20). Also fixed before the milestone closes, as the coordinator
asked: the section's labels took their colours from style sheets (the
unseen dot, the move word, the note, the age and the options dialog's
sentence) and now take palette roles or their own palette, and each line's
Log is a `quiet_tool_button` on the card's Base ground. Pause and Log are
held to their words' height and 6 pixels, so the header keeps its height
and the lines the accepted Lines rhythm (the chip's own height spread them
from 23 to 29 pixels apart).

### AC10 fourth look, 2026-12-08 (decided)

Fixed in `c24a130bb`. Session `67b02baf0a027ef15ecf73d7c5c05fef`, state
`~/.mask/attended-review/bpr2553-ac10-v004`, ready at sequence 3, host pid
33394 (Tailscale). One Accept/Reject build question,
`babysit-pause-filled`. Frozen root `/Users/jaeger/bpr2553-ac10-v005.jh5hmhja`
from `c24a130bb` (executable SHA-256 `5792764c6572…`, launcher `--check`
passed, fixture agent only); Now images (running, paused, Home paused)
captured offscreen from it.

Handed back at sequence 6 (2026-12-08T22:14Z): `babysit-pause-filled`
**Accept** (`630b4a7e`). Host stopped, frozen root removed. With it every
AC10 item is accepted: the label and the section as built (`b8d9a354`,
`a3707a13`), the Lines form and the chip (layout round `af4ba751…`), the log
table (`b883a42e`) and the one bordered Pause, filled while paused
(`630b4a7e`).

Known edge, found while re-running the course: the log's times are whole
seconds and an entry is unseen only when later than my last look, so an
entry written in the same second as a look reads as seen. The public path
now waits past Babysit's second before failing the check.

## Intended verification

Qt tests for the menus, the row and the log through the composed window, chosen by composition and not by subsystem. The owner's look (AC10) is an attended review on a frozen tests-on build whose fixture serves authored pull requests of which some are babysat, with a log already holding quiet notes and raises; one question per criterion, including one for the label.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
