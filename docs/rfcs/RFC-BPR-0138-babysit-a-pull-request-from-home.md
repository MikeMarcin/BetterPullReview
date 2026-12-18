---
id: "RFC-BPR-0138"
title: "Babysit a pull request from Home: BPR watches it and tells me when it is my move"
status: "Auto-Verified"
metadata: {"origin":"imported 2026-12-07 from the babysit-pr-v1 pack, where it was RFC-DRAFT-0001","inspected_revision":"9054d41629d9adf489dcc04a8e2904d8cebe9ce7","milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"baseline":"1469e64e152b56018158513599ce24921b7406b2"}
depends_on: ["RFC-BPR-0010", "RFC-BPR-0068", "RFC-BPR-0069", "RFC-BPR-0098"]
---

# Babysit a pull request from Home: BPR watches it and tells me when it is my move

## Problem and grounded current behavior

The owner wants BPR to "monitor one of my PRs and automatically take care of
things that don't need my attention or raise things that do for me", managed
"from the existing homescreen" ([note 1](assets/babysit-pr-v1/SOURCE_NOTES.md)). Today the
pull request is watched only as closely as every other row, and nothing
separates what needs the owner from what does not.

- Home decides one next move per authored row
  ([RFC-BPR-0098](RFC-BPR-0098-home-says-whose-move-my-pull-request-is.md)),
  from a batched read that keeps, per check, only `name status conclusion`
  (`home_pull_request_fragment`,
  [github_read_contract.cpp](../../src/adapters/github/src/github_read_contract.cpp)).
  That RFC records the consequence: "the rollup does not say which are
  required", so any failed check makes a row Failing. Which checks are
  required is read only when the pull request is opened
  (`github_required_check`,
  [github_read_model.hpp](../../src/application/include/bpr/application/github_read_model.hpp)).
- Nothing reads a check on any commit but the head's last, so a check that
  is also failing on the base branch looks like the author's failure.
- Home is fresh to within 300 seconds when asked
  (`personal_discovery_freshness_seconds`,
  [personal_discovery_host.hpp](../../src/application/include/bpr/application/personal_discovery_host.hpp)).
  A check that finishes is noticed when Home is next read.
- A queue notification fires once when a row enters an attention bucket
  (`step_queue_notifications`,
  [review_queue_notification.cpp](../../src/application/src/review_queue_notification.cpp)),
  and RFC-BPR-0098 added none for the next move: a pull request of mine that
  becomes Ready, Failing or Blocked tells me nothing until I look.
- The only things a person can set on a Home row are Ignore
  (`home_ignore`,
  [queue_enrollment_database.cpp](../../src/adapters/sqlite/src/queue_enrollment_database.cpp))
  and Follow. There is no way to say "this one matters now".
- No record is kept of what happened to a pull request while I was away.

The reference the owner named ([note 2](assets/babysit-pr-v1/SOURCE_NOTES.md)) solves this inside
an agent's session. Most of what it decides needs no agent: whether an event
is new, whether a check is required, whether the pull request is ready. This
RFC is that part. It writes nothing to GitHub and starts no agent.

## Proposed behavior and boundaries

### Babysitting is something I turn on for one pull request

An open pull request I authored offers **Babysit** in its Home row menu and
in the Pull Request menu, beside Follow. Turning it on makes it a **babysat
pull request**; **Stop babysitting** turns it off. Both are ordinary
controls. Starting changes nothing on GitHub and starts no agent.

- Babysitting is local state of the profile, keyed like Ignore (host,
  account, repository, pull request), and survives a restart.
- Babysit reads the pull request at once: the account's one batched read is
  sent now, or as soon as a read in flight answers, unless the rate floor, a
  rate limit's wait or Pause holds reads back. That first read records what
  already holds and raises nothing. (Owner amendment, 2026-12-08: "Read it
  immediately." It replaces "the next cycle reads it". The quiet first read
  was accepted the same day.)
- At most 8 pull requests are babysat per profile. A ninth is refused with
  that reason.
- It ends by itself when the pull request is merged or closed, or when the
  account can no longer read it. The ending is recorded and, for a merge,
  said once.
- **Pause babysitting** on Home pauses every babysat pull request of the
  profile: no babysat read, and nothing a later RFC of this pack adds. Home
  says it is paused for as long as it is. *(Owner, 2026-12-08, at the AC10
  look: Pause and Resume Babysitting are the Babysitting section's own
  control and in no row or pull request menu, where "it reads the same as
  stop"; D17. At the re-look, the same day: "Make it a button on the
  section header to save space." Pause or Resume stands on the section's
  header line, and Paused is a word there, not a sentence of its own; D19.
  In chat, of that look: "I think it can be a single button, can use fill
  color and label to denote pause resume. Give it an actual button border."
  One bordered button reads Pause, or Resume filled with the accent while
  paused, and no Paused word stands beside it; D20.)*

"Babysit" is the working word, from the owner's request. The owner judges
the label with the rest of the surface.

### The babysat read

While the application runs, the host reads every babysat pull request of an
account in one batched request per cycle, as Home's read is batched. A cycle
is 60 seconds while any of them has a check running or a merge state GitHub
has not computed yet, and 300 seconds otherwise.

- The read carries what the Overview already shows for an opened pull
  request and Home's batch does not: for each check its identity, whether
  it is required for this pull request, and its conclusion; and the
  conclusions of the same-named checks on the base branch's head. It is
  bounded as Home's fragment is: 50 checks, 50 reviews, 50 conversations.
- It uses the existing backoff, cancellation and stale-session refusal of
  queue refresh ([RFC-BPR-0010](RFC-BPR-0010-review-queue-observers-notifications.md)).
  When the account's remaining rate limit, read from the response header,
  is under 500, babysat reads stop until the limit resets, and the
  Babysitting section says so.
- A fact the host cannot provide (an older GitHub Enterprise Server, a
  refused field) is unknown. An unknown requirement counts every check as
  required, as today. Nothing is guessed.
- Nothing runs while the application is not running. On macOS it stays
  resident with no window (`native_empty_desktop_policy`,
  [profile_desktop.hpp](../../src/app/include/bpr/app/profile_desktop.hpp));
  elsewhere babysitting runs while a window is open. The first read after a
  start compares what it finds with what was last recorded, so what
  happened in between is still reported once, and the log says for how long
  nothing was watched.

### The core decides: quiet or raise

For each babysat read the core takes what was remembered, what was observed
and the time the host supplies, and decides for every change one of two
things: a **quiet note**, which is recorded and nothing more, or a
**raise**, which tells me. The same inputs give the same decisions; the core
reads no clock and performs no request.

| Observed | Decision |
|---|---|
| A check started, is running, or a required check passed | Quiet |
| A check that is not required failed | Quiet; counted in the row's sentence |
| A required check failed, and the same check is failing on the base branch's head | Quiet: "also failing on main". Raised only when it is the last thing in the way |
| A required check failed or did not finish (timed out, cancelled, never started) | Raise: Failing, naming the check |
| A check I was told had failed now passes on the same commit | Quiet; the earlier raise is withdrawn |
| A new head | Quiet; what was remembered about checks starts again for it |
| The branch conflicts with its base | Raise: Blocked |
| The branch is behind its base | Quiet, unless the base must be merged in and nothing else is in the way; then Raise: Blocked |
| A review that requests changes, or a conversation whose latest comment is someone else's and unresolved | Raise: Returned, once per round |
| An approval, a resolved conversation, a comment of my own | Quiet |
| A comment outside a review conversation from an account GitHub reports as a bot | Quiet |
| Approved, required checks passed, mergeable | Raise: Ready. Quiet when auto-merge is on, since GitHub will merge it |
| Reviewers have been awaited for 3 days with no review, comment or push | Raise: Still waiting, naming them; once per wait |
| The pull request merged or closed | Babysitting ends; a merge is said once |
| The pull request could not be read for 30 minutes | Raise: Not watched, with the reason; once |

A **round** is the time from the first new review or comment by someone else
until 10 minutes pass with none. One round raises once, however many
comments a reviewer or a review bot leaves in it.

Babysitting adds no next move. A babysat row's move is still RFC-BPR-0098's,
decided by the same table. It is decided from better facts: a failed check
that is not required, or that fails on the base too, no longer makes the row
Failing.

### What a raise is

A raise does three things and nothing else.

- **A local notification** with the existing notification preferences and
  privacy ([RFC-BPR-0010](RFC-BPR-0010-review-queue-observers-notifications.md)):
  no source and no comment bodies. Its title is the pull request's number and
  title, "#17 Fix the cache key on Windows"; its body says what happened and
  where, "build-linux failed · octo-org/review-repository". Activating it
  opens that pull request. A raise is notified once, and not again while its
  reason stands. (Owner amendment, 2026-12-08, rejecting a "Babysat pull
  requests:" title prefix: "You recognize your own pull request by its title
  faster than by its number." It replaces "in a category of its own,
  Babysat pull requests".)
- **The Babysitting section's line** gives what was raised, marked new, in
  the tone RFC-BPR-0098 gives that move. (Amended 2026-12-08 with Home
  below; it replaces "The Home row leads its sentence with what was
  raised".)
- **An entry in the activity log.**

### The activity log

Every babysat pull request keeps an activity log: what was observed, each
quiet note, each raise, and when babysitting started, paused, lost its read
and ended. An entry holds a time and words built from names, logins, counts
and short commit ids; never source or comment text. The log holds the last
200 entries and is kept for 14 days after babysitting ends.

### Home

> **Owner amendment, 2026-12-08** ([[BPR-2553]] design round, session
> `acf2f03d91882b081712b094a20fa813`, and chat). The owner rejected the row
> mark and the log popover: "Why not just a category on home?", then "Yes, a
> section", "They don't have to leave their sections though", "You can even
> design a compact form for babysit section, it doesn't have to look like the
> rest necessarily" and "Should probably give the main cards a babysit chip as
> well." This reverses P02 for babysitting. The text this replaces is kept
> below.

- Home gains a **Babysitting** section, first on the page in every
  arrangement, with a compact line per babysat pull request: its number and
  title, its next move in that move's tone, the newest log entry and how long
  ago, with a dot while that entry is one I have not seen (in the move's
  tone for a raise), and a **Log** button. A pull request whose babysitting
  ended by itself (merged, closed, no longer readable) keeps a line saying so
  while its log is kept, unless I remove it sooner. The section says when
  babysitting is paused and when the rate floor holds reads back, and its
  header counts babysat pull requests.
- A babysat row also **stays in its own section**, in RFC-BPR-0098 order,
  and carries a **Babysitting** chip.
- **Log**, on the section's line and as Babysitting Log in the row menu,
  opens the activity log, newest first, with a line where I last looked, as
  a table of two columns, the time and the message (owner, 2026-12-08, at
  the AC10 look; D18).
  Opening the pull request or its log counts as looking.
- **The section's line has a context menu**: Show in Home, Open on GitHub,
  Babysitting Options…, Babysitting Log and Stop Babysitting. Show in Home,
  or a double click on the line outside its title (which opens the pull
  request) and its Log, selects the pull request's row in its move section
  and scrolls to it; Open on GitHub opens the pull request's page as a Home
  row's does; an ended line offers only its log, its page and **Remove from
  Babysitting**, in Stop Babysitting's place, which takes the line and its
  log off the profile at once, before the 14 days are out. (Owner
  amendments: 2026-12-08, at the RFC-BPR-0139 look, "Babysitting options
  should be available on the context menu of the row in the babysitting
  section"; 2026-12-09, in chat, "From a babysit entry I must be able to jump
  to that pull request's row in Home" and the entry's menu "also gets Stop
  Babysitting" [[BPR-2557]]; 2026-12-17, "I should be able to go to the
  GitHub pr page from a babysitted context menu on home" [[BPR-2662]];
  2026-12-17, "I should be able to remove something from babysitting once
  it's merged. Right now it seems that it's just stuck there" [[BPR-2671]].)
- **Babysitting options…** in the row menu holds what I chose for this pull
  request: whether Ready and Still waiting are raised, and the waiting time
  (3 days by default). Defaults for new ones are in Settings, Home & queue.
- **At startup** the section is on Home at once, from the stored babysat
  set, while the account is still being checked with GitHub. Its lines wait
  under the application's loading look until the account and their facts
  arrive, then fill in. (Owner amendment, 2026-12-09, in chat: "why can't it
  show immediately and if its missing some data show a placeholder loading
  thing like we do elsewhere in the app". [[BPR-2557]].)
- No Babysat filter and no count in the My pull requests header: the
  section is exactly the babysat pull requests and its header counts them, so
  a filter would repeat it.

Replaced text (proposed P02, kept for the record):

> Sections do not change, following RFC-BPR-0098's settled choice of "a
> reason, not a section".
>
> - A babysat row carries a babysitting mark and stays in the section its
>   move puts it in. Its sentence adds the newest entry I have not seen:
>   "build-linux passed on a second run. Waiting on 2 reviewers."
> - The mark opens the activity log, newest first, with a line where I last
>   looked. Opening the pull request or its log counts as looking.
> - The View menu's filters gain Babysat, and the My pull requests header
>   counts babysat rows.
> - **Babysitting options…** in the row menu holds what I chose for this pull
>   request: whether Ready and Still waiting are raised, and the waiting time
>   (3 days by default). Defaults for new ones are in Settings.

### Boundaries

- This RFC writes nothing to GitHub and launches no agent. What a raise
  offers me to do about it, and how it makes itself obvious, is
  [the status RFC](RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md). What babysitting may do by itself is [the acts RFC](RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md),
  and what an agent may prepare is
  [the preparation RFC](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md).
- Only pull requests I authored are babysat here. Pull requests I reviewed
  are [the uninteresting-updates RFC](RFC-BPR-0140-an-uninteresting-update-is-marked-seen-for-me.md).
- No background service, no webhook and no hosted component. Babysitting is
  a closer, bounded read by the running application.
- The 0.4.2 activity notification and the queue notifications are
  unchanged. A babysat pull request's raise replaces neither.

The owner asked for the monitoring, the split between handling and raising,
and Home as the place (D01, D02). How this RFC does it is proposed and not
confirmed: P01 to P05 in the [decision record](assets/babysit-pr-v1/DECISIONS.md#decisions),
except where the owner amended it on 2026-12-08 (D12 to D16 there).

## Acceptance criteria

- **AC01:** Babysit and Stop babysitting are on the Home row menu and the Pull Request menu of an open pull request I authored and on no other; starting sends nothing to GitHub and starts no agent; the state survives a restart; and a ninth babysat pull request is refused with the reason.
- **AC02:** For each row of the decision table, a fixture with exactly those remembered and observed facts yields that decision from the core with no clock, request or Qt, and replaying the same observations yields the same decisions.
- **AC03:** A failed check that is not required, and a required check that also fails on the base branch's head, leave a babysat row's move unchanged and raise nothing, while the same facts on a pull request that is not babysat still read Failing; with requirements unknown, every failed check raises.
- **AC04:** A raise produces one notification titled by the pull request's number and title, without source or comment text, whose activation opens that pull request; the same standing reason does not notify again; and six comments in one round raise once. *(Amended 2026-12-08 by the owner; was "one notification in the Babysat pull requests category".)*
- **AC05:** With several babysat pull requests the host sends one batched request per account per cycle, at 60 seconds while a check runs and 300 seconds otherwise; with the remaining rate limit under 500 it sends none until reset and the row says so; and Pause babysitting stops every babysat read.
- **AC06:** After the application was not running while a check failed and a review arrived, the first read raises each once and the log says how long nothing was watched.
- **AC07:** A merged or closed pull request stops being babysat, a merge is said once, and its log remains readable for 14 days unless I remove it sooner with Remove from Babysitting, which takes its line and log away for good. *(Amended 2026-12-17 by the owner, [[BPR-2671]]; was "and its log remains readable for 14 days".)*
- **AC08:** The activity log lists observations, quiet notes and raises newest first with a line at my last look, holds no source or comment text, and never exceeds 200 entries.
- **AC09:** A babysat row keeps its section and RFC-BPR-0098 order and carries the Babysitting chip, and also appears in Home's Babysitting section, whose line gives its move and its newest log entry, marked while I have not seen it, and whose Log opens its activity log; the section lists exactly the babysat pull requests, and those that ended by themselves while their log is kept. *(Amended 2026-12-08 by the owner; was "A babysat row keeps its section and RFC-BPR-0098 order, carries the mark, and its sentence gives the newest entry I have not seen; the Babysat filter shows exactly the babysat rows.")*
- **AC10:** On a frozen build serving authored pull requests of which some are babysat, with a log that holds quiet notes and raises, the owner accepts the controls, the Babysitting section and its form, the row's chip, the log and the label. *(Amended 2026-12-08: "the row" became the section and the chip.)*

## Proposed delivery

[State and the decision](../issues/60-done/BPR-2551-babysitting-state-and-the-quiet-or-raise-decision.md),
[the babysat read and raises](../issues/60-done/BPR-2552-the-babysat-read-its-cadence-and-raises.md),
[Home](../issues/60-done/BPR-2553-home-starts-shows-and-stops-babysitting.md)
and [closeout](../issues/60-done/BPR-2554-close-rfc-0138.md)
form the first [milestone](plans/babysit-pr-v1/milestone-plan.json).
