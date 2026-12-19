# Review Tours

A Review Tour walks reviewers through a pull request: an ordered route of
stops, each a comment on selected lines. A tour is only its stops
([[BPR-2274]]); the pull request's description is yours, and
**Draft Description** beside the description in Author's Workflow tab
drafts it from the change for you to edit and **Save** ([[BPR-2281]]).
Reviewers need nothing installed; they see ordinary GitHub comments and a
**Start here** comment with **Previous** and **Next** links. AI is optional.

Start one with **Prepare review tour** (`Alt+T`) and add stops with **Add tour
stop** (`Alt+Shift+T`).

## Pointing a stop at other lines

Edit the stop, then choose **Pick new lines** in its **More** (…) menu,
between Enhance and the trash at the right end of the row with **Cancel**
and **Accept**. It is offered on every
stop, whether or not a push moved it. The stop's file comes in front under a
band that names the stop, says where it is now and what to do: select its
lines in the code, then **Use these lines**, or **Cancel** to return to the
stop still being written. While a stop is written, the code's own menu also
offers **Use these lines for stop N**. Reading the stop withholds both; no
code is copied. There is no shortcut for it and no linked code: a stop has
its own lines, and Pick new lines is how they change.

## Before you publish

- **Publish…** in the tour's head opens the tour page with what GitHub will
  show. Nothing reaches GitHub until you choose **Publish tour** there.
- Publishing needs every stop **Accepted**. **Accept** takes a stop as it is
  now, once it has a title, an explanation and chosen lines; if its lines
  changed or are gone at the current head, choose them again first. A stop
  whose text, lines or code there changes reads **Changed since accepted**
  until you accept it again; an unchanged stop stays accepted across a new
  head. No agent can accept a stop for you.
- The Markdown you see is exactly what is published.
- GitHub accepts at most 100 line comments and 64 KiB per review.
  BetterPullReview never truncates a tour to fit, so a large tour may not
  publish.
- Publishing never writes or edits the pull-request description. A tour
  published by an earlier build keeps whatever its description and comment
  already say.
- Not yet tested against live GitHub: file-level stops, stops outside the
  diff, edits to the **Start here** comment, and GitHub Enterprise Server.

If publication stops, a banner at the top of the publication panel names the
step, the reason, and what is and is not on GitHub, and the head reads
**Publishing stopped at step N of M**. Your draft is kept. A refusal before
the first write reads **Not published**; it applies to that attempt, and
earlier staged or published work is retained. **Check status** reconciles a
possibly sent operation, and **Resume** previews the captured plan before it
continues.
Use **Help > Export anonymized diagnostics…** to inspect the publication stages
and classified failure without including your stop text.

## How the tour is published

The plan uses the first form that carries every stop on the current
connection:

1. one review;
2. a mixed tour: one review plus standalone file or conversation comments;
3. compatibility comments.

The publication panel states the choice and the stops that forced it, for
example "Stop 2 points at an earlier version of the code, so it is sent as a
conversation comment." A stop outside the lines the diff shows is sent as a
file comment when the connection's recorded facts allow one. A tour that no
form can carry on this connection is refused before anything is sent; the
banner names the stops, what they need, and the two ways out, **Move those
stops** and **Use another connection**.

## Repairing a destination before publication

When the chosen form is not one review, **Keep it to one review instead**
lists each stop that cannot join the review, with its number, title and
reason, and the moves it already has. It changes nothing until you move a
stop. Select its linked title to open and scroll to that stop.

- **Re-pin to current head** is available for an earlier revision only when
  the exact Git mapping proves the selected bytes unchanged at the current
  head and the whole range fits a current diff hunk. It keeps the explanation.
  Changed, ambiguous, missing or unavailable source needs your own inspection
  and **Pick new lines**; BPR does not choose a replacement for it.
- **Move to nearest change…** previews the new line range and actual pinned
  source text. **Apply destination** makes one ordinary edit; **Cancel** keeps
  the original. The range can include the hunk's context: GitHub.com and the
  observed GHES 3.20.8 course accept up to three context lines from a change.
  A line four away is outside that hunk. BPR uses the provider's hunk bounds,
  rather than guessing them from the painted comparison.
- **Undo** and **Redo** restore the destination and update the blocker list.
  Explanations with explicit references to line numbers that moved need
  reaffirmation; other prose stays ready. The source preview expires if you
  edit the draft before applying it.

Once every stop is repaired, preview again: every stop is published in one
COMMENT review. Previewing or repairing sends nothing.

If you keep a historical or other incompatible destination, the tour is
published as a mixed tour, which is non-atomic. Eligible stops go into one
pending review; only the remainder become standalone comments, a conversation
comment opening with a source permalink or a file comment.
The review body lists the complete route, and Previous/Next crosses between both
kinds. The preview names exactly which stops will be outside Files changed.
Those conversation comments become visible before the final review submission,
so interruption can leave a partial tour.

Compatibility comments are the last form, used only when a mixed tour cannot
carry every stop. They publish the entire route as visible conversation
comments, also non-atomically.

**Publish as file comment** appears on a stop only when the provider has exact
supported file-operation facts for that source and scope. It is an ordinary
undoable choice; then preview the mixed outcome. A standalone file comment is a separate
visible write, with its own discussion identity, outside the pending review.
General tour support, a painted file or a line never proves this capability.
Unknown or denied operations leave the action unavailable. Current production
providers keep these file facts Unknown pending separate live qualification;
the positive recorded fixture is implementation evidence, not server enablement.

## Updating a published tour

Once a published tour has changes not on GitHub, the head offers **Update on
GitHub…**, which previews the update before anything is sent; an update
chooses the form the same way for the stops it adds. Reopening a tour reads
it back from GitHub. If someone edited it on the website, you choose between your version and theirs. Removing a stop leaves
its old comment and replies on GitHub. Mixed tours keep their original review
overview and both comment kinds through updates; the overview is changed last.

> [!WARNING]
> If publication ends with an unknown result, use **Check status**, then
> preview the captured plan and explicitly **Resume**. Confirmed comments keep
> their identities; an unresolved write is never repeated blindly.

## Writing assistance

The assist buttons rewrite a field or selection as one undoable edit; their
instructions live in [Settings](settings.md#review-preparation-writing-hooks).
AI text is never published without you, so check its claims.

The whole tour and each stop have separate conversations for
the selected agent. **Draft Tour** and that agent's whole-tour chat continue the
same native session. Small writing hooks remain separate requests.

The chat's header is one row: the part and its place, **Show in code**,
**History** and close. The part and its place each keep one line and end in an
ellipsis in a narrow column, with the whole of it in the tooltip; in the
narrowest column Show in code reads **Show**. Rows of buttons in the chat wrap
rather than run out of the column.

**History** is the same menu as the Agent tab's. **New session** is its first
item: it starts fresh in the selected chat and retains its earlier conversation
in History. It asks no clear-confirmation question and sends nothing until you
send a message. When choosing it would change nothing (nothing was asked in the
open session, a turn is running, the agent is at work on another part) it is
greyed and says why under its name. Below it each session is a row: click it,
or reach it with the arrow keys and press Return, to read it or continue it
after its revision and permissions are checked; its pencil renames it, its
trash can deletes it and its **i** says its turns and cost. The open session is
the ticked one. A storage refusal keeps the previous session selected. **Other
tour chats and detached history** opens retained chats for reading, including
removed stops and drafts left behind by Reset tour. It does not make them the
current draft's conversation. **Copy chat** copies the open chat as text, and
the last line names the revision the open session reads. A local draft's
discussion keeps no sessions: its header has Copy chat where History would be.

When the head changes, the chat shows its saved revision and the current head.
Choose **Continue old revision** to keep its exact native conversation and
workspace, or **New session** to work at the current revision. Choosing sends
no question. Changing the selected chat/history or the observed revision requires
choosing again. A continued answer and any source proposal retain the revision
the agent actually read; current tour facts still accompany the next question.

Starting or reopening a session preserves accepted tour text, sources, focus,
notes and comment drafts. **Reset tour** is separate: its existing confirmation
clears the active tour and proposal associations; **Undo reset** restores them.
Neither action deletes the agent's own transcript. Native conversations retain
previously sent context, even after its selection is removed; New session begins
without that older memory and receives the current selected context.

Each explicit tour message carries BPR's versioned guide and a complete current
snapshot. The snapshot separates confirmed lines, preparation **Ready**, your
acceptance of each stop, and publication eligibility, and includes pending proposals and recorded decisions.
**Source needs attention** describes changed, ambiguous, missing or unavailable
source evidence. **Lines not confirmed** means there is no confirmed source
binding; accepting an explanation does not supply one. To confirm a proposed
place, edit the stop, choose **Pick new lines**, select its exact lines, and choose
**Use these lines**. A confirmed author-selected replacement alone needs no
attention warning. Editing text or reordering preserves its confirmed binding.

After a head change, an answer must distinguish the revision its workspace read
from the observed head. Missing evidence stays unknown. Refreshing the tour sends
no question. Context updates accompany an explicit send, and the complete request
is refused if the required snapshot exceeds the 160 KiB carrier. Typed questions
have a separate 16 KiB limit.

Drafts stay on this computer; see
[Storage and diagnostics](storage-and-diagnostics.md). To work with tours from
a terminal, see the [tour CLI](tour-cli.md).
