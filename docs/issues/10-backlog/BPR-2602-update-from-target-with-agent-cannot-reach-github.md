---
schema: "implement-rfc.card.v1"
id: "BPR-2602"
title: "Update from target with agent sends a fetch, merge and push into the Agent tab's review session, which has no network, no remote and no credential, so the agent can only stop and report"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2602--BPR-2602--fac3e0c790d1.json","kind":"defect","found_by":"owner, 2026-12-09, Update from target with agent on a pull request they authored: the agent stopped before changing anything and reported that it could not reach the remote, that the workspace has no remotes and that it had no credential to push","related_cards":["BPR-2357","BPR-2361","BPR-1751","BPR-2307"],"related_rfcs":["RFC-BPR-0092","RFC-BPR-0129"]}
acceptance: [{"criterion": "AC1. Update from target with agent is offered in the Author tab (with the author's worktree) and no longer on Overview; Status keeps a shortcut that switches to the Author tab and starts the update there, absent wherever the Author tab's update is unavailable; it runs in the author's own worktree as an author change run, not an Agent tab turn", "outcome": "pending", "revision": "01889d886", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC2. No agent turn is told both to push and not to push; the update's contract is the author change-run contract", "outcome": "pending", "revision": "01889d886", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC3. Nothing is ever force-pushed or written to the target, and a head that moved since the press is not pushed over; pushing goes through the Author tab's existing Push", "outcome": "pending", "revision": "01889d886", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC4. A course runs real git fetch and merge against a local bare repository standing in for GitHub, not only the fixture agent's answer", "outcome": "pending", "revision": "01889d886", "evidence": {"kind": "observation", "detail": "Not started."}}, {"criterion": "AC5. Where the author's Git is not qualified (Windows, BPR-2588) the action is absent; core-only, architecture_boundaries and verify_documentation pass", "outcome": "pending", "revision": "01889d886", "evidence": {"kind": "observation", "detail": "Not started."}}]
---
# BPR-2602: Update from target with agent cannot reach GitHub


**Update from target with agent** ([[BPR-2357]]) asks the agent to fetch the
pull request's target branch, merge it into the head branch, resolve
conflicts and push. On a real pull request the agent cannot do any of the
steps that touch GitHub. It stops before changing anything and reports why:

```text
I stopped before changing anything: I can't reach the remote from this
session, so the branch has not been updated from <target>.

Blocked: this session has no approval to reach <host>. Both remote commands
needed approval that wasn't given:
  - git ls-remote <head repository> <head_ref> refs/heads/<target>
  - gh pr view <number> --json state,headRefName,baseRefName,headRefOid

  - Checking the pull request: I couldn't confirm that it's open, still
    targets <target> from <head_ref>, or that its remote head is still
    expected_head.
  - Getting <target>: the workspace has no remotes.
  - Pushing: a fast-forward push to the head branch needs both network
    access and a credential. This session has neither.

Done locally: I confirmed the workspace is at the expected head, with a
clean tree. I didn't fetch, merge, push, or create a checkout.

To finish the update, either approve network Git and gh access for this
session and ask again, or run it yourself in a disposable worktree: …
```

The agent behaved correctly. The button asks for something the session it
runs in was built not to allow.

## Observed

The owner, 2026-12-09, on an open pull request they authored, pressed
**Update from target with agent** on Overview. The Agent tab ran one turn.
The agent checked the workspace's head and stopped at the first remote
command. Nothing was fetched, merged or pushed.

## Cause

### The update runs as an ordinary Agent tab turn

`settle_target_update`
(`src/app/src/github_application/window_quick_ask.cpp`, around line 200)
builds the update prompt and its pull request binding (target repository
and ref, head repository and ref, expected head) and sends it with
`agent_tab_view::send_decided_prompt`. It asks for no allowance of its own.
That was the card's intent: [[BPR-2357]] AC2 says "The turn uses the
existing agent setup, permissions and workspace path", and
`docs/development/settings.md` says the action "uses your selected agent's
existing Git access and permissions".

That session is the review session. Three parts of it stop the update.

### No network or Git commands beyond reading

BetterPullReview's agent grant (`src/core/src/agent_grant.cpp`) gives a
reviewer's agent one of three levels: reads only, a scratch folder, or
builds and tests in the disposable checkout. None of them includes network
access or writing to a remote.

- Under Claude Code, `git ls-remote`, `git fetch`, `git push` and `gh` are
  not in the `--allowedTools` rules. A headless run cannot ask, so the
  commands are denied ("needed approval that wasn't given").
- Under Codex, the grant profile runs with the network off
  (`scratch_enforcement`: "Codex's sandbox holds its writes to the folder,
  with the network off").

### The workspace has no remote

The disposable checkout the agent works in is made without a remote on
purpose ([[BPR-1751]], RFC-BPR-0092 Q7). From
`src/adapters/git/src/installed_git_process.cpp`, around line 5719:

```cpp
// … and the workspace has
// no remote, so the agent's tools can read the history and blame
// without reaching the reviewer's remotes.
```

So even with network access the agent has nothing to fetch the target from
or push the head to, except by naming URLs itself.

### The Agent tab contract forbids pushing

Every Agent tab turn carries the family contract
(`AgentTabContract`, `src/core/src/prompt_request.cpp`, around line 13,
attached by `agent_tab_request` in `src/application/src/writing_hooks.cpp`,
around line 193):

```text
Do not push, comment, approve or publish anything on GitHub, and do not
change the reviewer's own checkout or branches; BetterPullReview gives you
no credential and publishes nothing for you.
```

The update prompt then says "Push only to the specified head repository and
ref." The agent gets both instructions in one request.

### Why the tests did not catch it

[[BPR-2357]] was verified with the fixture agent only (AC4), which answers
without running Git. No course has a real agent fetch, merge or push from
the Agent tab's session.

## Options

These are the directions found so far. None has been chosen.

### A. Give the update its own run and allowance

The update stops being an Agent tab turn and gets a run of its own:

- a checkout that has the head repository as a remote (and the target
  repository, when it is a fork's target), rather than the review
  workspace;
- network access, and the reviewer's own Git and `gh` credentials, for
  this run only;
- its own contract in place of the Agent tab's: push only to the head ref,
  never force-push, never write to the target, recheck the head before
  pushing.

This is the first agent run that writes to GitHub, so it changes the agent
policy and probably needs an RFC. It also has to say what Codex's and
Claude Code's own sandboxes allow, and what a launcher's sandbox does to it
([[BPR-2307]]).

### B. The agent merges, BetterPullReview fetches and pushes

The agent's part stays inside today's allowance:

- BetterPullReview fetches the target and the head through the Git
  adapter into a disposable checkout before the turn.
- The agent merges and resolves conflicts there, with the scratch or
  builds allowance, and pushes nothing.
- BetterPullReview shows the result, rechecks that the pull request is
  open and its remote head is still the expected one, and pushes the
  merge itself (fast-forward only) when the author confirms.

The agent never holds a credential. BetterPullReview takes on a fetch and a
push it does not do today, under the same authority checks as the press.

### C. Refuse before sending

Keep the feature as it is, but check before sending whether the selected
agent can reach GitHub and push from where it runs. When it cannot, the
button refuses with a sentence saying so, rather than spending a turn to
find out. The Agent tab contract's "Do not push" line no longer reaches the
update turn.

This does not make the update work in the default setup. It stops the
action from promising what it cannot do.

### D. Remove the action

Withdraw **Update from target with agent** from Overview and Status until
A or B is designed. The Settings → Prompts entry goes with it.

## Acceptance

To be written when an option is chosen. Whatever is chosen:

- AC1. A press of Update from target with agent either updates the pull
  request's head branch from its target, or is refused before any agent
  turn with a sentence saying why.
- AC2. No agent turn is told both to push and not to push.
- AC3. Nothing is ever force-pushed or written to the target, and a head
  that moved since the press is not pushed over.
- AC4. A course exercises the path that reaches GitHub (on the designated
  live test repository, or a stub that runs real `git fetch` and
  `git push` against a local bare repository), not only the fixture
  agent's answer.
- AC5. `core-only`, `architecture_boundaries`, and
  `python3 scripts/verify_documentation.py --root .` pass.

## Owner step

Choose an option. Then, on a pull request you authored that is behind its
target, press Update from target with agent and confirm the head branch now
contains the target, or that the button said why it could not.

## Out of scope

- Updating a pull request the reviewer did not author.
- Rebasing instead of merging.
- Agent runs that publish comments or reviews.


## Decision

Owner, 2026-12-09: "I think we should move this option into the Author tab and I think we should use the workspace of the author." The update becomes an author change run in the author's own worktree, which has its remotes and the author's Git, and leaves Overview.

Owner amendment, 2026-12-09: "let's remove it from overview, but we can have status still have a shortcut that takes you to author tab and does it". Status keeps a shortcut that switches to the Author tab and starts the same author change run there, under the same rules; it is absent wherever the Author tab's update is unavailable (no author worktree, Windows).

Owner, 2026-12-10, on pushing the result: "No not from then on, check box is right after you start the merge. Where the push will show up... like github auto-merge option", and "doesnt have to be literal checkbox, whatever the frontend design figures looks best". While an update runs, its Author row offers **Push when the merge finishes** where the push will show up, off for each new run and changeable until the run ends; it is not a setting. On, a clean merge is pushed through Author's existing Push (GitHub's branch read again, fast-forward only, never forced; stopped with a sentence when the branch moved). Off, Push is offered there when the merge finishes and the author presses it. The agent never pushes. The control chosen is a plain check box on the update row: the native toggle for a per-run yes/no, keyboard reachable, its words the whole promise, without the agent accent because it is the author's choice.
