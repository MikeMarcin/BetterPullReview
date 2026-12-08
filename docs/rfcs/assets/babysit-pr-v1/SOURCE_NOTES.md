# Source notes, 2026-12-07

The owner's words from the authoring session, and what the reference they
named says. This file is the preserved original: do not edit a note once it
is here. Each note is numbered only so the RFCs and the decision record can
cite it.

1. The request, whole:

   > Design a babysit-pr like functionality for BetterPullReview, see
   > https://github.com/t3dotgg/tstack/blob/main/skills/babysit-pr/SKILL.md
   > for an idea but i'm sure there are others with the same idea. The point
   > is to have BPR monitor one of my PRs and automatically take care of
   > things that don't need my attention or raise things that do for me. I
   > think we should be able to manage this from the existing homescreen.
   > It's going to be most useful for my PRs but there might also be a useful
   > mode for auto marking uninteresting changes on reviewed PRs as seen.
   > There's probably even some decisions we can safely make
   > non-agentically. And there's maybe room for agentic dispatch at
   > different roles/model/effort levels -- but i'm less sure about that
   > part. /author-rfc pack for this.

   No other statement was made before this pack was written. Nothing in it
   was shown to the owner first.

2. The reference, read on 2026-12-07 from
   `raw.githubusercontent.com/t3dotgg/tstack/main/skills/babysit-pr/SKILL.md`
   and summarised here in this pack's words, not quoted. It is an agent
   skill, so the agent's own session is the babysitter:

   - **Watches:** required checks failing or going green, new reviews and
     comments from people and review bots, conflicts with the base, and the
     base moving under the pull request (behind, or new base commits that
     touch the pull request's files).
   - **Does itself:** checks every bot finding against the source before
     touching code; fixes real findings and real check failures, telling
     repository failures from infrastructure flakes; replies with a written
     reason to a false positive and resolves it; declines scope-creep
     requests with a reason and lists them as follow-ups; rebases when the
     base requires it, pushes and waits for green again.
   - **Leaves to the person:** merging, unless they asked for it; closing an
     overlapping pull request; any blocked state or question.
   - **How it waits:** one watcher per pull request and never a hand-written
     polling loop; it acts only on checks and comments newer than the latest
     push; it remembers the events it has already reported; it says nothing
     when an event needs no action; and it treats an exhausted GitHub rate
     limit as a reason to wait, not to retry.
   - **Its stop:** required checks green, the gating reviewers have reviewed
     the head and no conversation is unresolved; or the pull request merged
     or closed.

3. Other things with the same idea, named from the authoring session's own
   knowledge and not read for this pack: Claude Code's `/steward` and
   desktop Auto-fix (watch a pull request, handle check failures, conflicts
   and review comments, never merge); GitHub's own auto-merge and merge
   queue (merge when requirements are met, keep the branch current);
   Mergify and Kodiak (rule-driven update, rerun and merge); review bots
   that fix their own findings. A second reference skill at
   `openai/codex/.codex/skills/babysit-pr` was looked for and not found (HTTP
   404), so nothing is taken from it.

4. The owner, the same day, after reading the pack as first written (five
   RFCs):

   > One thing im concerned about is by default we're turning off MCP in our
   > agent configs but we probably need MCP to reach teamcity to figure out
   > what exactly failed

   RFC-DRAFT-0006 and the changes to RFC-DRAFT-0004 that name check tools
   were written in answer. The owner has not seen them.

5. The owner's answers, the same day, to the questions the authoring session
   put after the pack was written. The questions as put: Q1, should
   babysitting ever fix, push or reply by itself; Q2, may it update a branch
   from its base; Q3, does a carried file receipt keep Accepted or only its
   read state; unattended agent runs, which change the rule that nothing
   runs without a press and spend with nobody present; Q4, build tiers at
   all.

   > Q1: for the first version it should never do it by itself, but it
   > should come with obvious notifcations that you need to take action and
   > simple easy (ideally one-button) ways to address the issue. It should
   > not be asking me for every little quibble I want only one significant
   > decision to make for most common issues. What I'm trying to replace is
   > the attended manual loop where I would go to an agent in my terminal,
   > ask it what the status of the PR is and ask it to address any issues.
   >
   > Q2: for the first version let's ask like Q1 said by default, but yes we
   > can have an option to allow it to auto merge base if branch freshness
   > is the only thing stopping the gated commit.
   >
   > Q3: keep it
   >
   > Unattended agent runs: I think turning on the babysit on the PR in
   > question is the press.
   >
   > Q4: defer, I think we could manage this in the skill prompt hooks we'll
   > add to BPR, if not then we can revist.

   RFC-DRAFT-0007 was written in answer to Q1, and RFC-DRAFT-0002, 0003,
   0004 and 0005 were revised for the others. The owner has not seen those
   texts.

6. The owner's answer, the same day, to Q6 as the authoring session put it:
   whether Address it's one press should run through the push and the
   replies, or stop once to show them.

   > Q6: if there's actual replies to make they should become draft comments
   > on the BPR review and the babysit should direct me to approve them. I
   > guess we don't have a good UX for this right now so we may need to
   > create a new one. We have sort of a mix of UXs that nearly fill it with
   > pr review reports and comments added to a review... if you could add
   > replies to a review on github I would just do that but since we cant
   > we'll need something else to see a bunch of diverse draft replies in a
   > view. I guess we have filters in discuss. So to be clear for a babysat
   > review that needs real replies and changes I want that to be a decision
   > to Address the feedback, a decision to implement or iterate on the
   > agent's solution to the feedback, and then a decision to push the
   > changes and post the replies.
   >
   > I think maybe only one press was taken too literal. What I don't want
   > is to individually get spammed with so many questions and dialogs that
   > babysit is more painful than doing it outside of the tool myself.

7. The owner, a few minutes later, while the pack was being revised for
   note 6:

   > That middle part of implement/iterate is possibly a loop with more
   > decisions btw if we choose iterate. And even after implement we may
   > want to iterate again.
   > I think this address feedback workflow is something that belong as a
   > first class feature and probably not shoehorned in.

   RFC-DRAFT-0008 was written in answer to notes 6 and 7, and RFC-DRAFT-0007
   was cut back to what babysitting adds. The owner has not seen those
   texts. Grounding for RFC-DRAFT-0008 was read on `main` at
   `1469e64e152b56018158513599ce24921b7406b2`.
