# Babysit a pull request: proposed pack

The owner turns babysitting on for a pull request from Home. BetterPullReview
then reads it more closely than the rest, keeps quiet about what is not
theirs to act on, tells them once when it is their move, and keeps a log of
what happened meanwhile. Where they allow it, it also does two mechanical
things on GitHub, marks an uninteresting update to a reviewed pull request
seen, and has an agent prepare the answer they would have asked for. A
raise then comes with its status and one button. Where the answer is
changes and replies, the button opens Address feedback, which this pack
makes a workflow of three decisions that works with or without
babysitting.
Nothing here has been implemented, and nothing has been imported: the IDs
are provisional.

The owner's words and the reference they named are in
[SOURCE_NOTES.md](SOURCE_NOTES.md). [DECISIONS.md](DECISIONS.md) is the
single record of what the owner said, what is only proposed, the open
questions, the deferrals, the checks run on this draft and the unevaluated
execution eligibility. [AMENDMENTS.md](AMENDMENTS.md) lists what this
changes in adopted text, and [GLOSSARY.md](GLOSSARY.md) fixes the words.

## The RFCs

| RFC | Outcome | Writes to GitHub | Runs an agent |
|---|---|---|---|
| [RFC-DRAFT-0001](RFC-DRAFT-0001-babysit-a-pull-request-from-home.md) | Babysit from Home: a closer read, a quiet-or-raise decision made by the core, one notification per raise, an activity log | No | No |
| [RFC-DRAFT-0002](RFC-DRAFT-0002-babysitting-reruns-a-check-and-merges-the-base-in.md) | Two acts, each off until allowed: rerun a check that did not finish; merge the base in when that is all that is left | Two named writes | No |
| [RFC-DRAFT-0003](RFC-DRAFT-0003-an-uninteresting-update-is-marked-seen-for-me.md) | On a pull request I reviewed, an update that changes nothing I would read is marked seen, and a real one shows only what is new | No | No |
| [RFC-DRAFT-0004](RFC-DRAFT-0004-babysitting-has-an-agent-prepare-the-answer.md) | Four read-only questions prepared before I arrive, under a budget | No | Yes, where allowed |
| [RFC-DRAFT-0006](RFC-DRAFT-0006-a-check-question-can-use-the-tools-i-named.md) | Check tools: the servers or tools of an agent's own that a check question may use, so a failure reported from a build server such as TeamCity can be read | No | Gives one question named tools |
| [RFC-DRAFT-0007](RFC-DRAFT-0007-a-raise-comes-with-one-decision-and-one-button.md) | A raise comes with its status and one button: Rerun, Merge the base in or Ask again, each one write; or Address feedback, which opens the decision that is waiting. I am told when one is | On a press | No |
| [RFC-DRAFT-0008](RFC-DRAFT-0008-addressing-feedback-is-three-decisions.md) | **Not babysitting: a feature of its own, amending RFC-BPR-0122 to 0124.** Addressing feedback is three decisions: Address feedback, Implement or Iterate…, Push and post replies. Replies are draft comments read together in one view | On the third decision | On the first two |
| [RFC-DRAFT-0005](RFC-DRAFT-0005-each-kind-of-preparation-runs-on-the-agent-model-and-effort-i-chose.md) | **Deferred by the owner.** A tier of agent, model and effort per kind of question | No | Chooses which |

## The line this pack draws

The reference is an agent that watches a pull request and then fixes,
pushes, replies and resolves by itself. The owner's rule for a first
version: it never does those by itself, a raise is obvious, and most issues
cost one significant decision. So:

1. **Decided without an agent.** What is new, which checks are required,
   whether a failure is also on the base, whether the pull request is
   ready, whether an update changes anything I reviewed. The core decides
   these from observed facts.
2. **Prepared by an agent, with nobody present.** Answers that wait for me,
   started because I turned Babysit on. No answer causes a write, a seen
   mark or a disposition, and the only thing such a run reaches outside
   BetterPullReview is a check tool I named.
3. **Done on a press.** The status says what is wrong and one button
   answers it. A single write is sent by that press. A response with
   changes and replies is three decisions in Address feedback: take it up,
   implement or iterate as often as I like, then push and post, on a page
   that shows every change and every reply first.
4. **Done without a press, only where I turned it on.** Exactly two writes:
   rerun a check, merge the base in.

Babysitting never merges a pull request, forces, rebases, approves or
resolves a conversation.

## Cards and plan

Twenty-five proposed cards are in [cards/](cards/). The canonical grouping
is [milestone-plan.json](milestone-plan.json), with its
[schema](milestone-plan.schema.json); [MILESTONES.md](MILESTONES.md) is
generated from it. `watch-and-raise` comes first and is usable alone.
`mechanical-acts` and `uninteresting-updates` both follow it and are
independent of each other. `check-tools` and `address-feedback` depend on
no other milestone. `prepared-answers` follows `uninteresting-updates` and
`check-tools`. `one-write-buttons` follows `mechanical-acts`, and
`raise-to-decision` follows that, `prepared-answers` and
`address-feedback`. The deferred tiers RFC is in no milestone.

`address-feedback` could be imported as a pack of its own: nothing in it
refers to babysitting. It is kept here because the babysitting hand-off
depends on it and draft IDs do not reach across packs.

Start from the [implementation entrypoint](IMPLEMENTATION_PROMPT.md).
