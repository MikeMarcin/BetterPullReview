# Design record

## Scope and provenance

Pack `babysit-pr-v1`, authored 2026-12-07 and revised four times the same
day: for the owner's concern about MCP ([note 4](SOURCE_NOTES.md)), for
their answers to five questions (note 5), for their answer on how a
response is decided (note 6) and for their statement that addressing
feedback is a feature of its own (note 7). The owner's words and the
reference they named are in [SOURCE_NOTES.md](SOURCE_NOTES.md). Grounded
against `main` at `9054d41629d9adf489dcc04a8e2904d8cebe9ce7`; RFC-DRAFT-0008
and its amendment at `1469e64e152b56018158513599ce24921b7406b2`. The
pack is not imported: its IDs are provisional. No review of it has been
performed; none was requested.

## Decisions

Settled means the owner said it. Proposed means the author of this pack
chose it and the owner has not confirmed it. The owner has read summaries
of the pack in the authoring session, not the RFC texts.

| Decision | Requirement/acceptance | Status and actual answer | Rationale/consequences | Depends on / affected artifacts |
|---|---|---|---|---|
| D01: BPR monitors one of my pull requests, handles what does not need me and raises what does | RFC-DRAFT-0001 to RFC-DRAFT-0005 | Settled. "The point is to have BPR monitor one of my PRs and automatically take care of things that don't need my attention or raise things that do for me." ([note 1](SOURCE_NOTES.md)) | It is turned on per pull request, not for everything. | All |
| D02: it is managed from Home | Watch RFC AC01, AC09 | Settled. "I think we should be able to manage this from the existing homescreen." | No new window and no new section. | DRAFT-0003 |
| D03: author it as a pack | This pack | Settled. "/author-rfc pack for this." | Authoring only; no import and no implementation mandate. | All |
| D04: babysitting never fixes, pushes or replies by itself in a first version; a raise is obvious and comes with a simple, ideally one-button, way to address it; most common issues cost one significant decision | Status RFC, all criteria; Preparation RFC AC03 | Settled, answering Q1. "for the first version it should never do it by itself, but it should come with obvious notifcations that you need to take action and simple easy (ideally one-button) ways to address the issue. It should not be asking me for every little quibble I want only one significant decision to make for most common issues. What I'm trying to replace is the attended manual loop where I would go to an agent in my terminal, ask it what the status of the PR is and ask it to address any issues." ([note 5](SOURCE_NOTES.md)) | The status RFC: a status and one button per raise. How literally "one-button" was meant for a response with changes and replies is D09. Q1 is closed. | RFC-DRAFT-0007; DRAFT-0019 to DRAFT-0021 |
| D05: the base is asked about by default; an option lets babysitting merge it in by itself when being behind is the only thing in the way | Acts RFC AC05; Status RFC AC03; amendment A3 | Settled, answering Q2. "for the first version let's ask like Q1 said by default, but yes we can have an option to allow it to auto merge base if branch freshness is the only thing stopping the gated commit." | Merge the base in is a button on the raise and, where turned on, an act. Q2 is closed. | DRAFT-0006, DRAFT-0019 |
| D06: a carried receipt keeps Accepted | Updates RFC AC05; amendment A4 | Settled, answering Q3. "keep it" | P11 as written. Q3 is closed. | DRAFT-0008 |
| D07: turning Babysit on for a pull request is the press that preparation runs start from | Preparation RFC AC01; amendment A6 | Settled. "I think turning on the babysit on the PR in question is the press." | No second opt-in. Preparation is on with babysitting where an agent is set up, and can be turned off per pull request. | DRAFT-0011 |
| D08: tiers are deferred | RFC-DRAFT-0005 | Settled, answering Q4. "defer, I think we could manage this in the skill prompt hooks we'll add to BPR, if not then we can revist." | RFC-DRAFT-0005 is Deferred, with no cards and in no milestone. Q4 is closed. | RFC-DRAFT-0005 |
| D09: a response with changes and replies is three decisions, not one press and not a question per step; replies become draft comments on the review, read together, and babysitting directs me to them | Address feedback RFC AC06, AC07, AC11; Status RFC AC05 | Settled, answering Q6. "if there's actual replies to make they should become draft comments on the BPR review and the babysit should direct me to approve them ... we'll need something else to see a bunch of diverse draft replies in a view ... I want that to be a decision to Address the feedback, a decision to implement or iterate on the agent's solution to the feedback, and then a decision to push the changes and post the replies. I think maybe only one press was taken too literal. What I don't want is to individually get spammed with so many questions and dialogs that babysit is more painful than doing it outside of the tool myself." ([note 6](SOURCE_NOTES.md)) | The one-press chain is withdrawn. Nothing an agent wrote reaches GitHub before a press on a page that shows it. Q6 is closed. "I guess we have filters in discuss" is a suggestion for the view, not a choice of it (P25). | RFC-DRAFT-0008; RFC-DRAFT-0007 |
| D10: implement or iterate is a loop, and I may iterate again after implementing | Address feedback RFC AC03, AC05 | Settled. "That middle part of implement/iterate is possibly a loop with more decisions btw if we choose iterate. And even after implement we may want to iterate again." ([note 7](SOURCE_NOTES.md)) | Iterate… is on the proposal and on the result, with no limit on rounds. | DRAFT-0023, DRAFT-0024 |
| D11: addressing feedback is a feature of its own, not a part of babysitting | Address feedback RFC, all criteria; amendment A8 | Settled. "I think this address feedback workflow is something that belong as a first class feature and probably not shoehorned in." ([note 7](SOURCE_NOTES.md)) | A new RFC that works without babysitting and proposes an amendment to the adopted RFC-BPR-0122 to 0124. Babysitting only opens it and tells me when a decision is waiting. | RFC-DRAFT-0008; DRAFT-0022 to DRAFT-0027 |
| D12: babysitting is a section of Home; each babysat row also stays in its own section, with a Babysitting chip | Watch RFC AC09, AC10 (amended) | Settled 2026-12-08, reversing P02. In the [[BPR-2553]] design round (session `acf2f03d91882b081712b094a20fa813`) the owner rejected the mark and the log candidates: "Why not just a category on home?" Asked whether that reverses P02, in chat: "Yes, a section", then "They don't have to leave their sections though", "You can even design a compact form for babysit section, it doesn't have to look like the rest necessarily" and "Should probably give the main cards a babysit chip as well." | The section is first on Home with a compact line per babysat pull request and its Log; the row keeps RFC-BPR-0098's section and order and carries a chip. The Babysat filter and the My pull requests header count are dropped: the section is exactly the babysat pull requests and its header counts them (author's call, recorded here). The form and the chip were chosen from rendered candidates before the build (session `af4ba751b514c82a8f7199b512d1d9ea`, 2026-12-08): Lines, "one line each, with move, newest entry, age and Log", over Strip and Cards; the chip accepted; "go build it". | DRAFT-0003 ([[BPR-2553]]) |
| D13: a notification is titled by the pull request's number and title | Watch RFC AC04 (amended) | Settled 2026-12-08, rejecting the "Babysat pull requests:" prefix: "Title: #17 Fix the cache key on Windows / Body: build-linux failed · octo-org/review-repository. You recognize your own pull request by its title faster than by its number." | The body says what happened, then the repository; other raises drop their move word the same way ("Conflicts with main · owner/repo"). The title comes from Home, never from the babysat read. | DRAFT-0002, DRAFT-0003 |
| D14: the first read after Babysit raises nothing | Watch RFC AC02 | Settled 2026-12-08: accepted as built. | What already holds when I press Babysit is not news. | DRAFT-0001 |
| D15: Babysit reads at once | Watch RFC AC01, AC05 | Settled 2026-12-08, rejecting "wait for the next cycle": "Read it immediately." | The account's one batched read goes now, after a read in flight, or when the rate floor or a wait allows. | DRAFT-0002 |
| D16: a babysat row's sentence | Watch RFC AC09 | Unanswered in the design round and made moot by D12: the move rows add only the chip, and the section's line gives the newest entry, marked while unseen (author's call, shown at the AC10 look). | | DRAFT-0003 |
| D17: Pause and Resume Babysitting are the Babysitting section's control | Watch RFC AC05, AC10 | Settled 2026-12-08, rejecting the controls at the AC10 look (session `3851f486ae1a854760c57a49f537e1af`, decision `097a42e8`): "Pause babysitting should be on the the section on home, it's very confusing as a context menu option on a PR because it reads the same as stop." | One button beside the section's status sentence names what it does (Pause Babysitting or Resume Babysitting); no row menu or Pull Request menu holds it. | DRAFT-0003 ([[BPR-2553]]) |
| D18: the activity log is a table of the time and the message | Watch RFC AC08, AC10 | Settled 2026-12-08, rejecting the list at the AC10 look (decision `66f91da6`): "I would like it to be a table with columns for the timestamp and messages". | Newest first; the line where I last looked spans both columns. The same look accepted the built section (`a3707a13`) and the word Babysit (`b8d9a354`). | DRAFT-0003 ([[BPR-2553]]) |
| D19: Pause is a button on the Babysitting section's header line | Watch RFC AC05, AC10 | Settled 2026-12-08, rejecting a Pause on a row of its own at the AC10 re-look (session `3657b991abd0cd4c5279dc5723e35b61`, decision `6014ac16`): "Make it a button on the section header to save space." The same re-look accepted the log table (`b883a42e`). | The header reads Pause, or Paused beside Resume; the button's accessible name and tooltip say Pause Babysitting or Resume Babysitting. The header is no taller for it, and no sentence about pausing takes a row. Refines D17. | DRAFT-0003 ([[BPR-2553]]) |
| D20: Pause and Resume are one bordered button whose label and fill say the state | Watch RFC AC05, AC10 | Settled 2026-12-08 in chat, rejecting the third AC10 look (session `f5ef4f16ddf88235c5777be04ce297bf`, `babysit-pause-in-header`, no decision recorded in the session): "I think it can be a single button, can use fill color and label to denote pause resume. Give it an actual button border." | Running, a raised face with a border reads Pause; paused, the face is filled with the palette's Highlight and reads Resume. No Paused word beside it and no style sheet. Refines D19. | DRAFT-0003 ([[BPR-2553]]) |
| P01: the working word is Babysit, and babysitting is per pull request, at most 8 per profile | Watch RFC AC01, AC10 | Proposed. The word is the owner's ("babysit-pr like"); the label in the product is judged at the look. | 8 bounds the closer read. | DRAFT-0001, DRAFT-0003 |
| P02: a mark and a sentence on the row, not a section | Watch RFC AC09 | Reversed by the owner on 2026-12-08 (D12). Was proposed following the owner's settled choice in RFC-BPR-0098, "a reason, not a section". | Babysat rows stay where their move puts them. | DRAFT-0003 |
| P03: one batched read per account per cycle, 60 seconds while a check runs and 300 otherwise, none under 500 remaining; only while the application runs | Watch RFC AC05, AC06 | Proposed. | No service and no webhook. On macOS the application stays resident; elsewhere babysitting needs an open window. | DRAFT-0002 |
| P04: the quiet-or-raise table, decided by the core | Watch RFC AC02 to AC04; amendment A1 | Proposed. The owner expects "some decisions we can safely make non-agentically". | Optional checks and checks that also fail on the base stop raising; a round of comments raises once; Ready is quiet when auto-merge is on; waiting 3 days raises once. | DRAFT-0001 |
| P05: a notification category for babysat raises | Watch RFC AC04; amendment A1 | Amended by the owner on 2026-12-08 (D13): no category title prefix. | Changes RFC-BPR-0098's boundary "No notification category is added", for babysat rows only. | DRAFT-0002 |
| P06: an act is sent under a babysitting grant, given by turning that act on for that pull request; both acts are off by default, and the same writes are buttons on the raise | Acts RFC AC01, AC08, AC10; amendment A3 | Proposed; "off by default" is the owner's for the base (D05) and extended to the rerun by the author. | A second kind of grant beside the one-shot one. | DRAFT-0005 |
| P07: Rerun checks has three values (Never, Checks that did not finish, Any failed check once), once per check per commit | Acts RFC AC02 to AC04; amendment A2 | Proposed. | Changes RFC-BPR-0068's boundary on rerunning jobs. Never reruns what also fails on the base. | DRAFT-0005 |
| P08: the remaining conditions of the automatic merge of the base: a merge, never a rebase; never when it would dismiss an approval or that cannot be read; once per base head, 6 in 24 hours | Acts RFC AC05 to AC07; amendment A3 | Proposed. That it exists, and when, is D05. | Changes a product-contract non-goal, as D05 allows. | DRAFT-0006 |
| P09: the never list | Acts RFC AC10 | Proposed. The reference also leaves merging to the person ([note 2](SOURCE_NOTES.md)). | Babysitting cannot merge, close, push, force, rebase, resolve, reply, approve, dismiss, change reviewers, labels, description or draft state, or switch auto-merge. | DRAFT-0005 |
| P10: uninteresting means same shown change, set aside as generated, Excluded, or gone from the pull request; anything uncomputable is interesting | Updates RFC AC02 to AC04 | Proposed, on the owner's suggestion: "there might also be a useful mode for auto marking uninteresting changes on reviewed PRs as seen". | Deterministic; no agent decides it. | DRAFT-0008 |
| P11: an uninteresting file keeps its whole receipt, Accepted included, with its origin recorded | Updates RFC AC05; amendment A4 | Settled as to Accepted (D06). The origin and Show as new are proposed. | Changes the rule that a receipt survives only on unchanged material, for babysat pull requests. | DRAFT-0008 |
| P12: an update of only uninteresting files is marked Seen automatically, for commits only, undoable; a dismissed approval or new request still needs me | Updates RFC AC06 to AC08; amendment A5 | Proposed. | Never approves and never marks a comment read. | DRAFT-0009 |
| P13: a setting, off by default, babysits every pull request I review | Updates RFC AC01 | Proposed. | Without it the mode is a press per pull request. | DRAFT-0009 |
| P14: preparation runs are four existing questions, and no others | Preparation RFC AC02 to AC04; amendment A6 | Proposed. What starts them is D07. | Changes the rule that nothing runs without a press, for these runs only. | DRAFT-0011 to DRAFT-0013 |
| P15: the budget: once per subject; 6 per pull request and 20 per profile in 24 hours; one at a time; 5.00 dollars where reported; 5 minutes; a raise waits 3 minutes | Preparation RFC AC05 to AC08 | Proposed. The numbers are the author's and are settings. | Counts, because not every agent reports cost. | DRAFT-0011 |
| P16: no answer causes a write without a press: not a rerun, a Seen, a receipt, a disposition or a reply | Preparation RFC AC03 | Proposed, and what D04 requires. See Q5. | Other people's text reaches these runs with nobody watching; an answer that can do nothing cannot be turned against the owner. | DRAFT-0011 |
| P17: three tiers, a tier per kind, and one step up for size or "cannot tell" | RFC-DRAFT-0005 | Deferred (D08). | Kept for the revisit. | None |
| P18: Check tools, a per-agent list of names from its own MCP configuration; the check question runs with exactly those and nothing else, pressed or prepared | Check tools RFC AC01 to AC07; amendment A7 | Proposed, on the owner's concern: "by default we're turning off MCP in our agent configs but we probably need MCP to reach teamcity to figure out what exactly failed" ([note 4](SOURCE_NOTES.md)). | Changes two adopted rules: a fresh run keeps MCP off, and the check question has no tools. MCP servers stays Off by default. Without it a build server's failure can only be answered "cannot tell". | DRAFT-0017; RFC-BPR-0104, RFC-BPR-0119 |
| P19: naming a tool is the owner's statement that it is safe with nobody present; one list serves the pressed and the prepared question; single tools can be named to leave out ones that write | Check tools RFC AC03, AC05; Preparation RFC AC11 | Proposed. D07 makes every preparation run start on the Babysit press, which makes this the one place an unattended run reaches outside BetterPullReview. | BPR cannot tell a reading tool from a writing one. The alternative is a second, shorter list for prepared runs only. | DRAFT-0017, DRAFT-0013 |
| P20: the status, and one button per raise: Rerun, Merge the base in, Ask again, Address feedback, Fix the failure, Open the conflict, Open on GitHub, Check now | Status RFC AC01 to AC04 | Proposed, to meet D04. | The status is assembled by the core; no extra agent run. A button either sends one write or opens the decision that is waiting. Ready gets no merge button: merging stays outside BetterPullReview. | DRAFT-0019, DRAFT-0020 |
| P21: the Feedback area is a workflow of stages decided by the core (the feedback, the proposal, changes and replies, published); Implement is one press that accepts the proposal as shown, runs one change run and drafts the replies and the commit message; every control of the adopted route stays as a tool inside its stage | Address feedback RFC AC02, AC04, AC11, AC12; amendment A8 | Proposed, to meet D09 and D11. | Nine presses become three. Accepting each proposal, keeping each file, a separate commit and a separate request for replies are no longer steps. | DRAFT-0023, DRAFT-0024 |
| P22: Address feedback starts the evaluation when none is current and an agent is set up, and is then drawn as an agent control; Without an agent opens the items and starts nothing | Address feedback RFC AC01; amendment A8 | Proposed. Changes RFC-BPR-0122's "It is an ordinary control: it starts no agent." | Otherwise the first decision would be two presses wherever nothing was prepared. | DRAFT-0023 |
| P23: obvious means a notification that says what is wrong and opens the status, a count on the application's icon and its menu bar or tray item, and the button always on a raised row; no repeated reminders | Status RFC AC08 | Proposed, to meet D04's "obvious notifcations". | Still no new Home section (P02). | DRAFT-0019 |
| P24: Iterate… takes one sentence about the whole or about what I selected and shows no dialog; on the proposal it is a further read-only turn; on the result it is a further turn of the Changes session and a redraft of the replies it affected; what I set or edited by hand is kept | Address feedback RFC AC03, AC05 | Proposed, to meet D10. | Uses RFC-BPR-0115's existing follow-up turn. | DRAFT-0023, DRAFT-0024 |
| P25: a replies view shows every unsent draft reply with what it answers, editable in place, with discard and hold back and no approval per reply; its place and layout are chosen by the owner from rendered candidates, a Draft replies filter in Discuss being the first | Address feedback RFC AC07, AC14 | Proposed, to meet D09. The owner: "we may need to create a new one" and "I guess we have filters in discuss". | A design round comes before the Qt work. The view also serves replies written by hand. | DRAFT-0022, DRAFT-0025 |
| P26: the result page is the preview; Push and post replies makes the commit itself, from the files the runs changed and I did not revert, with an editable drafted message; Re-request review is ticked for reviewers who requested changes; nothing is resolved unless ticked; a reply to a fixed item ends with the commit | Address feedback RFC AC08, AC09; amendment A8 | Proposed. Changes RFC-BPR-0124's "Publish response makes no commit" and its unticked Re-request review. | "Push the changes" is one decision only if it includes the commit. Asking again is on because handing the pull request back is the point. | DRAFT-0026 |
| P27: a failed required check is an item of the workflow, with Fix and Not from this change and no reply; alone it offers the workflow as Fix the failure | Address feedback RFC AC10; Status RFC AC02 | Proposed. Widens RFC-BPR-0122's feedback items. | The terminal loop addresses "any issues", and a second workflow for failures would double every decision. | DRAFT-0023 |
| P28: a run of the workflow that ends on a babysat pull request while I am not looking at it is a raise that opens the waiting stage; babysitting takes no decision in the workflow | Status RFC AC05, AC06 | Proposed, to meet D09's "the babysit should direct me to approve them". | The only run babysitting starts in it is the prepared evaluation (D07). | DRAFT-0020 |

## Open frontier and explicit deferrals

Q1 to Q4 and Q6 are answered (D04, D05, D06, D08, D09) and the consent for
unattended runs is settled (D07). No question blocks import or any
milestone but the use of check tools in `prepared-answers`. Two remain the
owner's; each recommendation is the author's and is not an answer.

- **P19. May a run nobody is present for use the check tools the owner
  named?** Recommended: yes, one list. DRAFT-0013's use of them is not
  ready until confirmed.
- **Q5. May an agent's "flaky" or "unrelated" verdict trigger the one
  permitted rerun by itself?** P16 says no; it becomes the Rerun button on
  the raise. Recommended: no. Affects nothing unless the answer is yes.

Of the proposals, three change adopted behavior the owner has not seen
stated and are the ones to read first: that Address feedback can start an
agent (P22), that publishing makes the commit (P26), and that a failed
check is a feedback item (P27).

The budget's numbers (P15) and every other number in the pack are the
author's and are settings; none was discussed.

Deferred, with the boundary each leaves:

- **Fixing, pushing and replying with no press at all.** Settled as not
  for a first version (D04).
- **Tiers of agent, model and effort** (D08): the owner expects to manage
  this in the skill prompt hooks BPR will gain, and to revisit if not.
- **A merge button for a Ready pull request.** Merging stays outside
  BetterPullReview; the button opens GitHub.
- **Merging a pull request**, and resolving a conflict from the workflow.
  A conflict is raised and its button opens RFC-BPR-0115's Merge target in;
  auto-merge stays the owner's switch on the Overview.
- **Sending several draft replies together outside Address feedback**, for
  a pull request I review. The replies view shows them; each is still sent
  on its own there.
- **Approving replies one by one**, and any limit on the size of a change
  before it may be published. The result page shows everything; the press
  is the approval.
- **Watching while the application is not running**: a service, a login
  item or a webhook. Babysitting catches up at the next start.
- **Babysitting every pull request I open.** It is per pull request for
  authored ones; only reviewed ones have a setting (P13).
- **Babysitting a pull request I neither authored nor reviewed.**
- **Rules per repository or shared with a team**, such as accounts whose
  comments never raise.
- **A cheap first pass that decides whether to run a costlier one**, and a
  job split among several agents.
- **Marking GitHub's Viewed checkbox** from a carried receipt.
- **BPR reading a build log itself**, and any knowledge of a particular
  build server. The tool is the agent's.
- **Tools for the other questions.** Only the check question gains any.

## Checks and confirmation

1. **Structural validity.** `python3 <implement-rfc>/examples/milestone-plans/validate.py milestone-plan.json`
   answered "Structurally valid; references and semantic coverage
   unchecked." [MILESTONES.md](MILESTONES.md) is that validator's
   `--render` output. Unchecked: that the draft selectors resolve after
   import, and that the exits cover every requirement. With the pack in
   the working tree, `python3 scripts/verify_documentation.py --root .`
   answered `DOCUMENTATION_OK`; that gate checks the repository's
   documentation rules, not this design.
2. **Design readiness.** All eight milestones have defined behavior and
   acceptance. `prepared-answers` is ready except the use of check tools in
   DRAFT-0013 (P19). `address-feedback` has one decision left to the owner
   inside it, by design: the choice of the replies view and stage layout
   from rendered candidates (DRAFT-0022), before DRAFT-0023 to DRAFT-0026
   do Qt work. Every other milestone needs no further answer.
3. **Confirmation.** The owner's statements in notes 1 and 4 to 7: D01 to
   D11. The owner read the authoring session's summaries and answered its
   questions; no RFC text, no number and none of P01 to P28 as worded was
   confirmed. The pack was not reviewed or grilled.
4. **Execution eligibility.** Not evaluated by authoring, and the pack is
   not imported. DRAFT-0013 waits on BPR-2080 and BPR-2108. The
   `address-feedback` cards build on, and amend, work that is in Backlog
   or Parked: BPR-2066, BPR-2068, BPR-2106, BPR-2108 to BPR-2110 and
   BPR-2112. Amendment A8 says how those cards are reconciled.

## Continuation

Next action: the owner answers P19, or sends the pack to `grill-rfc`; then
import through implement-rfc, publishing amendment A8 before any card of
RFC-BPR-0122 to 0124 or of `address-feedback` is started. Artifacts: the
[overview](README.md), the eight RFCs (one Deferred), [cards/](cards/), the
[glossary](GLOSSARY.md), the [proposed amendments](AMENDMENTS.md), the
[plan](milestone-plan.json) and the
[implementation entrypoint](IMPLEMENTATION_PROMPT.md).
