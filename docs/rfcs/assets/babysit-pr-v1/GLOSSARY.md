# Glossary

Words this pack uses in one sense only. They sit beside the words Home
already has: a **next move** (RFC-BPR-0098), **Seen** (the row's local mark
for new commits), a **receipt** (the ledger's record for one file) and a
**press** (an explicit control).

- **Babysitting.** What BPR does for one pull request the owner chose:
  read it closely, decide what is quiet and what is a **raise**, and keep an
  **activity log**. Avoid: watching (GitHub's Watch is a subscription),
  following (Follow is a Home membership), observing (observer rules enroll
  pull requests by pattern), monitoring.
- **Babysat pull request.** A pull request with babysitting on. One the
  owner authored is raised for; one the owner reviewed has its
  **uninteresting** updates marked seen.
- **Babysat read.** The bounded, batched read of the babysat pull requests,
  on its own cycle. Not Home's read and not the activity poll.
- **Quiet note.** A decision that something happened and is not the owner's
  to act on. It is an **activity log** entry and nothing more.
- **Raise.** A decision that the owner is needed: one notification, the
  Home row's sentence and an **activity log** entry. A raise is not a
  **next move**; the move stays RFC-BPR-0098's.
- **Round.** The first new review or comment by someone else, and
  everything after it until 10 minutes pass with none. A round raises once.
- **Activity log.** The record of observations, **quiet notes**,
  **raises**, **acts** and **preparation runs** for one babysat pull
  request. It holds names and counts, never source or comment text.
- **Act.** A write to GitHub that babysitting makes without a press at the
  time. There are two: Rerun checks and Merge the base in. An act is decided
  without an agent.
- **Babysitting grant.** The permission an act is sent under: given by
  turning that act on for that pull request, bound to the pull request, the
  account and the act. Distinct from the one-shot grant of a pressed write.
- **Update.** On a reviewed pull request, the change from the owner's
  returning point (RFC-BPR-0116) to the new head.
- **Uninteresting / interesting.** A file of an **update** is uninteresting
  when it has the **same shown change**, is set aside as generated, is
  Excluded, or left the pull request. Every other file is interesting, and
  so is every file when that cannot be computed. Avoid: trivial, noise.
- **Same shown change.** Under the owner's diff options, the lines a file
  removes and adds, in order, are the same at both ends of the **update**.
- **Origin.** What a **receipt** records when babysitting carried it: that
  it was carried, and for which reason. A receipt from a press has none.
- **Preparation run.** A read-only agent question that babysitting starts
  for a babysat pull request, within the budget. Its result is a **prepared
  answer**. Avoid: background run, auto-run.
- **Prepared answer.** The agent's claim from a preparation run, waiting
  where a pressed answer would appear, marked as prepared.
- **Status.** What a babysat pull request's mark opens: where it stands,
  what is wrong, what the button will do, and one button. The first
  sentence of the terminal loop it replaces.
- **Address feedback.** RFC-BPR-0122's control, and the name of the
  workflow it opens. The first of the three **decisions**. Under the name
  Fix the failure when the only item is a failed check. Avoid: Address it,
  which this pack used for a one-press chain the owner withdrew.
- **Decision.** One of the three presses a response costs: Address
  feedback, Implement, Push and post replies. A round of **Iterate…** is
  not one: it keeps the stage where it is.
- **Stage.** Where a response stands, decided by the core from what
  exists: the feedback, the **proposal**, changes and replies, published.
- **Proposal.** The agent's evaluation shown whole: a disposition, reason
  and plan per item, and the questions only the owner can answer.
- **Implement.** The second decision: the proposal is accepted as shown,
  one change run makes the fixes, and the replies and the commit message
  are drafted. It commits nothing and sends nothing.
- **Iterate…** The owner's words about a proposal or a result, answered by
  a revised one. A loop with no limit.
- **Result.** The page of the changes-and-replies stage. It is the preview
  of what the third decision sends.
- **Replies view.** Every unsent draft reply of a pull request in one
  pass, each with what it answers. Its place and layout are not chosen.
- **Hold back.** To keep one draft reply out of a publication. It stays a
  draft.
- **Check tools.** The names, from an agent's own MCP configuration, of the
  servers or single tools a check question may use to read the build it
  asks about. Empty by default. Not the agent's MCP servers setting, which
  is about conversations.
- **Tier.** Deferred with its RFC. Quick, Standard or Thorough: a saved
  agent with an optional model and effort, used for **preparation runs** of
  the kinds assigned to it.
