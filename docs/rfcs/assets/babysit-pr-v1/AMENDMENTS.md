# Proposed amendments to adopted text

This pack changes eight sets of adopted rules and extends several RFCs
without changing what they require. The sources were read on `main` at
`9054d41629d9adf489dcc04a8e2904d8cebe9ce7`, and A8's at
`1469e64e152b56018158513599ce24921b7406b2`. Authoring leaves the live text
unchanged; each owning milestone applies its own through `implement-rfc`,
and only after the owner has confirmed the proposal behind it.

A1 to A6 are scoped to a babysat pull request, or to a preparation run: a
pull request that is not babysat keeps today's rules to the letter. A7 is
scoped to the check question, pressed or prepared. A8 is not scoped to
babysitting: it changes Address feedback for every pull request I
authored.

## A1. RFC-BPR-0098: a babysat row has a notification, and better facts

Source: [RFC-BPR-0098](../../RFC-BPR-0098-home-says-whose-move-my-pull-request-is.md),
"Boundaries" and "One next move per authored row". Milestone
`watch-and-raise`; proposals P04 and P05.

| Before | After |
|---|---|
| "No notification category is added." | One category is added, Babysat pull requests, used only for the raises of a babysat pull request. |
| "Required checks passed" is every check of the head's rollup passed or skipped, "since the rollup does not say which are required"; any failed check makes a row Failing. | Unchanged for a row that is not babysat. A babysat row's move is decided from which checks are required for that pull request and from the same checks on the base branch's head: a failed check that is not required, or that also fails on the base, does not make it Failing. |

Preserved: the table, its order, the sections, the sentences and the rule
that the move is decided from facts the host observed.

## A2. RFC-BPR-0068: one rerun, under a babysitting grant

Source: [RFC-BPR-0068](../../RFC-BPR-0068-inspect-commit-checks.md):
"Downloading logs, embedding external websites, rerunning jobs and executing
repository code are outside this pack." Milestone `mechanical-acts`;
proposals P06 and P07.

After: the sentence stands for every check surface that RFC defines. Apart
from it, babysitting may ask the provider to rerun a required check's
failed jobs, once per check per commit, where the owner turned Rerun checks
on for that pull request. BPR still downloads no log, embeds no website and
executes no repository code.

## A3. Product contract: updating a branch from its base, and a second grant

Source: [product-contract.md](../../../architecture/product-contract.md#explicit-non-goals),
the non-goal "Creating, changing PR metadata other than the explicitly
previewed description body, review requests chosen in People and the
author's draft state, merging, closing, or rebasing pull requests." Milestone
`mechanical-acts`; decision D05; proposals P06, P08 and P09.

After: merging, closing and rebasing a pull request remain non-goals.
Updating a babysat pull request's branch with a merge of its base, under
the conditions and limits of the acts RFC, is the one exception. By
default it is a button the owner presses on the raise; it happens without a
press only where the owner turned that on for the pull request (owner,
2026-12-07).

The rule that a GitHub write is "an explicit gesture ... under a one-shot
user grant bound to the accepted pull request and the acting account"
([BPR-2329](../../../issues/60-done/BPR-2329-auto-merge-shown-and-controlled-on-the-overview.md))
gains a second kind of grant: the babysitting grant, given by turning an act
on, bound to one pull request, one account and one of the two acts. Every
other write keeps the one-shot grant.

## A4. RFC-BPR-0007: a receipt can survive a new head on the same shown change

Source: [RFC-BPR-0007](../../RFC-BPR-0007-local-review-ledger-actionability.md)
and its implementation rule, "A receipt survives exactly when the compared
material identity is unchanged" (`carry_over`,
[review_ledger.hpp](../../../../src/core/include/bpr/core/review_ledger.hpp)).
Milestone `uninteresting-updates`; decision D06; proposal P10.

After: unchanged for a pull request that is not babysat. On a babysat pull
request a receipt also survives when the file is uninteresting as the
uninteresting-updates RFC defines, and then it records its origin. A receipt
gains an origin; a receipt made by a press or by presenting a file has none.

## A5. The row's Seen can be automatic, for commits only

Source: Seen and Approve again
([BPR-2049](../../../issues/60-done/BPR-2049-seen-and-approve-again-for-an-approval-with-new-commits.md)),
whose Seen "Marks the new commits and comments seen", and the product
contract's non-goal "automatically changing review disposition". Milestone
`uninteresting-updates`; proposal P12.

After: on a babysat pull request whose update has only uninteresting files,
BPR marks the new head Seen without a press. That Seen covers the commits
and never a comment, says it was automatic, and is undone by Show as new.
The non-goal stands as written: a local Seen and a file's receipt are not a
review disposition, and no verdict, defect state or GitHub state changes.

## A6. A preparation run starts without a press at the time

Sources: "every AI action originates from an explicit visible user command"
(`agent_entry_point`,
[agent_chat_scope.hpp](../../../../src/core/include/bpr/core/agent_chat_scope.hpp));
[RFC-BPR-0116](../../RFC-BPR-0116-a-returning-pull-request-says-what-changed-and-whether-a-comment-was-addressed.md),
"Nothing starts either run but the reviewer's press. Opening, refreshing or
returning to a pull request launches no agent.";
[RFC-BPR-0119](../../RFC-BPR-0119-ask-the-agent-why-a-check-failed.md),
whose question is asked from a press; and
[RFC-BPR-0123](../../RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md),
"None starts without a press". Milestone `prepared-answers`; decision D07;
proposals P14 to P16.

After: each sentence stands for the control it describes. Apart from them,
on a babysat pull request babysitting may start the same four questions as
preparation runs, within the budget, unless the owner turned Agent
preparation off for it. Turning Babysit on is the explicit visible command
they originate from (owner, 2026-12-07: "turning on the babysit on the PR
in question is the press"). Opening, refreshing or returning to a pull
request still launches no agent, and every other run of Address feedback
keeps its press as A8 leaves it.

## A7. The check question may run with tools the owner named

Sources: [RFC-BPR-0104](../../RFC-BPR-0104-agent-scratch-folder-and-opt-in-builds.md),
amendment of 2026-11-12, "a fresh one-off run (RFC-BPR-0101's amendment of
2026-11-12) keeps MCP off whatever the setting says" (`mcp_servers_for`,
[agent_run_policy.hpp](../../../../src/core/include/bpr/core/agent_run_policy.hpp));
and [RFC-BPR-0119](../../RFC-BPR-0119-ask-the-agent-why-a-check-failed.md),
owner decisions of 2026-11-12, "It is one model call with no tools: the
context it needs is in the request." Milestone `check-tools`; proposals P18
and P19.

| Before | After |
|---|---|
| Every fresh one-off run keeps MCP off. | Unchanged, except the check question on an agent that has Check tools: it is given exactly the named tools and nothing else. |
| The check question's first answer is one model call with no tools. | Unchanged while the agent's Check tools is empty. With names in it, the first answer is still a fresh run with nothing saved, and may call those tools. |
| A conversation's MCP servers follow the agent's MCP servers setting alone. | Unchanged, except the Agent tab conversation that Ask more on a check answer opened or continued: its launches are given exactly the agent's Check tools as the first answer's is, whatever MCP servers says (owner's choice B, 2026-12-10, [[BPR-2604]]). |

Preserved: MCP servers stays Off by default and keeps its two values; the
pull request's checkout's servers never load; BPR downloads no log and
passes no credential; every other fresh run stays tool-less; and every
other conversation's servers follow MCP servers alone.

## A8. Address feedback becomes a workflow of three decisions

Proposed by [RFC-DRAFT-0008](RFC-DRAFT-0008-addressing-feedback-is-three-decisions.md).
Milestone `address-feedback`; decisions D09 to D11; proposals P21, P22 and
P24 to P27.

**Live sources**, all status Proposed, last changed at
`c5ee33a5f7f43dd6e7bde5d1948ba2b19a4026b9`:
[RFC-BPR-0122](../../RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md),
[RFC-BPR-0123](../../RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md),
[RFC-BPR-0124](../../RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md),
and their plan `address-review-feedback-v1`
([milestone-plan.json](../../plans/address-review-feedback-v1/milestone-plan.json)).
Touched without a change of rule:
[RFC-BPR-0115](../../RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md)
and
[RFC-BPR-0114](../../RFC-BPR-0114-commit-and-push-a-local-pr-draft-through-the-authors-own-git.md).

**Rationale.** The owner asked for three decisions, a loop of implement or
iterate, replies read together as draft comments, and no stream of
questions ([notes 6 and 7](SOURCE_NOTES.md)). The adopted route is nine
presses with no order and no way to iterate.

| Source and criterion | Before | After |
|---|---|---|
| RFC-BPR-0122, Address feedback; AC01 | "It is an ordinary control: it starts no agent." | It opens the workflow at its current stage. With no current evaluation and an agent set up it starts Evaluate feedback and is drawn as an agent control; Without an agent starts nothing. |
| RFC-BPR-0122, Feedback is a working area; AC04 | Items are unresolved conversations and reviews with summary text. | Also one item for each required check that failed on the head, with Fix and Not from this change and no reply. |
| RFC-BPR-0122, the Feedback area | A list of items beside the draft's other areas. | The same items, in a workflow whose stage the core decides: the feedback, the proposal, changes and replies, published. |
| RFC-BPR-0123, Evaluate feedback; AC01 | "The author accepts it or chooses another disposition, item by item or for all proposals at once. Nothing is accepted automatically." | Unchanged as a tool. Implement is the press that accepts the proposals as shown. Iterate… revises the proposal from the author's words as a further read-only turn. |
| RFC-BPR-0123, Fix accepted items and Draft replies; AC03, AC05, AC08 | Two operations, each with its own press. | Both stay as tools. Implement runs the change run and then the reply drafting on one press. Iterate… on the result is a further turn of the Changes session and a redraft of the replies it affected. |
| RFC-BPR-0123, Draft replies | "A reply drafted after the fix is committed may name that commit." | Replies are drafted before the commit exists. The core adds the commit to replies to fixed items at posting. The check that a named commit is on the branch stands. |
| RFC-BPR-0124, Publish response; AC01, AC09 | "Publish response…" opens a preview that is then pressed. | The result page is the preview, and Push and post replies is the one press. |
| RFC-BPR-0124, Order; AC03 | "Kept changes that are not committed block the plan with that reason; Publish response makes no commit." | The press makes one commit through the author's own Git, of the files the workflow's runs changed and the author did not revert, with the message shown on the page. Other changes in the worktree are left and named. |
| RFC-BPR-0124, Publish response; AC05 | "**Re-request review**, unticked" | Ticked for each reviewer whose review requested changes. Still requested only when ticked. |
| RFC-BPR-0124, Post the replies | Every kept draft reply is posted. | Every draft reply not held back is posted. |
| RFC-BPR-0115, the run's changes | "Each file offers **Keep** and **Revert**." | Unchanged. In the workflow a file not reverted counts as kept at the third decision. |

**Preserved.** The association and its verification, placement of an item
and that no place is guessed, dispositions as private preparation, the
complete no-agent path, reviewers' text as marked quoted data, the grant
and exclusions of a change run, that the agent makes no commit and posts
and resolves nothing, the order push, observe, post, the rules for failure,
resumption and never posting twice, no force push, no resolution the
author did not tick, the built-in prompts and their purpose IDs, and
RFC-BPR-0124's Waiting on Home. The product contract's non-goal
"Automatically publishing AI output" is untouched: nothing is published
without a press on a page that shows it.

**Consequences for adopted work.** BPR-2105 is done and stands; its
control gains the behavior in the first row. In Backlog, none started:

| Card | Consequence |
|---|---|
| BPR-2106, feedback items, placement and dispositions | Stands. Gains the failed-check item. |
| BPR-2108, Evaluate feedback | Stands. The evaluation must be able to take a further turn. |
| BPR-2109, Fix accepted items in one run | Stands as the operation Implement starts. |
| BPR-2110, Draft replies and the commit reference check | Stands as the operation Implement starts; replies no longer name a commit when drafted. |
| BPR-2112, Publish response in order | Changed most: the page is the preview, and the press makes the commit. |
| BPR-2113, Home reads Waiting after a response | Stands. |
| BPR-2107, BPR-2111, BPR-2114, the three closeouts | Judge the amended text. |

**New and unresolved.** New: the replies view, Iterate…, hold back, Fix
the failure. Unresolved by design: the place and layout of the replies
view and the stages, which the owner chooses from rendered candidates
(DRAFT-0022). Unconfirmed: every "After" above is a proposal.

**Proposed reconciliation.** One live amendment to the three RFCs and to
the plan `address-review-feedback-v1`, published through `implement-rfc`
when RFC-DRAFT-0008 is imported and before BPR-2106 or any later card of
that plan is claimed. The changed exits are a changed requirement, so this
is an explicit plan amendment, not a compatible refinement. The cards of
`address-feedback` in this pack add the stages, Iterate…, the replies view
and the publishing press on top of those cards; whether they are built as
separate cards or folded into the amended BPR cards is the importer's
choice. Next authorized action: none until the owner confirms the
proposal.

## Additions that change no existing requirement

- **RFC-BPR-0010** defines queue refresh with backoff, cancellation and
  notification privacy. The babysat read and its notifications use them as
  written.
- **RFC-BPR-0122** already has the Feedback tab say when the worktree is
  behind the pull request. After Merge the base in, that is how the author
  learns their local branch is behind.
- **RFC-BPR-0134**'s "The agent's own tools" group gains one row, Check
  tools. The launch profile is unchanged.
- **RFC-BPR-0069** already requests a reviewer. Ask again uses that
  operation as written.
- **The draft roster** (BPR-2092 to BPR-2094) already knows every unsent
  draft reply and that it is sent on its own. The replies view is a
  presentation of it.
- **RFC-BPR-0121**, when built, counts agent work by feature. A preparation
  run's feature is babysitting. Its statement that budgets are not in that
  RFC stands; the budget here is babysitting's own.
