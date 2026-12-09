---
id: "RFC-BPR-0066"
title: "Separate authored pull requests on Home"
status: "Auto-Verified"
area: "BPR"
depends_on: ["RFC-BPR-0010","RFC-BPR-0026"]
metadata: {"mandate_revision":"home-authored-r1","milestone_plan":{"id":"home-authored-v1","path":"docs/rfcs/plans/home-authored-v1/milestone-plan.json"}}
---

# RFC-BPR-0066: Separate authored pull requests on Home

## Adoption and implementation

Adopted on 2026-10-11 under mandate `home-authored-r1`, including the accompanying Home amendment and the settled Q1 waiting placement. RFC_BASE_SHA: `b87b7e4ae8f62696c3af88abe3c943eaef65c6f5`. The [import record](assets/home-authored-v1.LIVE_IMPORT.md) retains the original draft and amendment. [[BPR-1388]] owns all five criteria and final reconciliation; historical RFC0032 A8 human/native obligations remain unchanged.

## Problem and grounded current behavior

The owner asked on 2026-10-11: “I want the reviews where i am the author to
be separate from Needs Me on home”. The same session's answer below settles
the placement of authored PRs waiting on reviewers.

The queue already knows authorship through `queue_membership.Role` and
`queue_membership.Authored` in [the core membership model](../../src/core/include/bpr/core/review_queue.hpp).
However, [the attention policy](../../src/core/src/review_queue_attention.cpp)
gives unread discussion and other actionable activity precedence over waiting
for reviewers. [Home's group mapping](../../src/adapters/qt/src/review_landing_model.cpp)
uses only that attention bucket. An authored PR with unread comments therefore
lands in **Needs me**; an authored PR merely waiting for reviewers lands in
**Waiting on others**; quiet or unknown authored PRs land in **Following**.
The core's [authored attention tests](../../tests/core/review_queue_attention_tests.cpp)
explicitly preserve unread activity over waiting. Separating authorship must
retain that information.

[Personal Home](RFC-BPR-0026-personal-review-home-pr-url-navigation.md)
and [calm Home](RFC-BPR-0032-calm-home-and-accounts-surfaces.md)
currently specify the old placement. The accompanying
[proposed amendment](assets/home-authored-v1/proposed-home-amendment.md) identifies the affected live
contracts and historical evidence; it does not modify them.

## Behavior and boundaries

### Separate ownership from attention

An enrolled PR authored by the account represented by its exact queue identity
never appears in Home's **Needs me** section or contributes to that section's
count or summary. Recognize both accepted author-role membership and authored
discovery membership, even when other enrollment reasons coexist. Authorship
for one host/account must not classify another account's row, and missing
authorship evidence must not be guessed from display text.

Other people's PRs retain their existing Needs me or Following placement.
Each exact queue identity appears in one active section. Recently viewed stays
a separate history and resume surface and may still contain the same PR.

### Section membership

**Decision Q1 — resolved on 2026-10-11.** The owner answered: “Keep waiting
PRs in ‘Waiting on others’”. This settles the waiting placement; the full document was adopted under mandate
`home-authored-r1`. No material design questions remain open.

Preserve **Waiting on others** for authored rows whose current core bucket is
`authored_awaiting_reviewer_action`. Put all other authored rows in **My pull
requests**, including actionable, quiet and unknown rows. The existing core
precedence still applies: an authored PR with unread comments belongs in My
pull requests even if reviewers are also awaited; it returns to Waiting on
others when its current bucket becomes waiting-only.

Home's section order is **Needs me → My pull requests → Waiting on others →
Following → Recently viewed**.

### Keep activity visible

My pull requests uses the existing row anatomy. Its reason sentence identifies
the PR as mine and retains the observed activity, including unread counts,
quiet or unknown detail. Its rows keep the existing state words and colours;
authorship is not a new attention state. The section header uses neutral theme
roles because its rows can have different states. Collapsed, it shows its row
count and a concise summary of actionable and unread activity, with unknown
detail never counted as quiet. The core's current bucket remains the source of
whether a row is actionable; moving a row does not mark anything read or
change its review state.

### Fit the existing Home controls

Apply the section order above inside every Organization, Repository or
Account group. With State headers off, keep each section's rows contiguous
and keep authorship readable in row text and accessible descriptions. Existing
account chips, filters and sorting operate over the same eligible rows;
section order comes first and the chosen sort applies within each section.
Counts and summaries describe the rows admitted by those filters.

Use the existing sticky, collapsible panels and keyboard behavior. My pull
requests starts expanded, including on upgrade: a saved collapse of Waiting
on others must not silently hide newly separated actionable PRs. Thereafter
its top-level collapse persists per window. Preserve other saved view choices
and the [existing session-only collapse of named groups and their bands](../issues/60-done/BPR-0783-add-group-state-headers-account-chips-and-filter-to-home.md).
Waiting on others retains its own saved collapse independently.

Empty sections stay absent. A Home containing only authored rows still shows
those rows; an empty Needs me section does not trigger the whole-queue empty
message. Existing filtered-empty, saved-repository onboarding, signed-out and
public-preview behavior continues under [the current Home specification](../ux/workbench-specification.md#home).
Accepted refreshes update rows by stable identity and preserve the current
selection and opening target when that identity remains present.

### Scope and ownership

The core supplies the deterministic authorship/section decision alongside
unchanged attention facts; the host carries accepted projections and persists
view state; Qt presents them using existing theme, layout and interaction
conventions. Concrete types and storage mechanics belong to implementation.

This changes Home's active GitHub PR sections. Discovery scope, enrollment and
departure, freshness reporting, notifications, repository-drawer attention
counts, Review Cycles and remote effects retain their existing contracts.
In particular, the repository drawer may still count activity on authored PRs;
Home's Needs me count describes only its own section. No additional provider
read or full PR load is needed to arrange already accepted queue rows.

## Acceptance criteria

- **AC01:** With an authored PR and another person's PR both carrying unread
  activity, only the latter appears or counts in Needs me. Author-role and
  authored-discovery inputs produce the same separation, scoped to each row's
  account identity.
- **AC02:** Changing an authored row between actionable, waiting, quiet and
  unknown activity produces the placement defined under Section membership,
  with one active row and no loss or fabrication of its activity explanation.
  In particular, unread activity moves it from Waiting on others to My pull
  requests while preserving its unread count. Its Home placement
  does not change notification eligibility or repository-drawer attention.
- **AC03:** The rendered Home preserves the separation, accurate filtered
  counts and readable activity through every Group value, both State headers
  settings, collapse and keyboard navigation. An authored-only queue remains
  visible; empty sections add no empty panels.
- **AC04:** After upgrading and restarting two windows with different saved
  Home views, My pull requests initially appears expanded and subsequently
  retains each window's own collapse choice. Unaffected view choices and the
  documented lifetime of named group collapse remain intact.
- **AC05:** Through the composed application's accepted refresh and ordinary
  row actions, the same exact PR remains selected and opens in the intended
  window after its activity changes; section arrangement adds no provider
  work. Existing Recently viewed, onboarding and signed-out courses remain
  valid for their unchanged behavior.

## Verification and execution record

Closed for AC01–AC05 at product candidate `a34080e0fbce7d7e8d9fdade436aa5826e21e4a5` by [[BPR-1388]]. The [ledger](../verification/RFC-BPR-0066.md) binds all criterion evidence and remaining native limits. Required RFC dependencies RFC0010 and RFC0026 are Auto-Verified. No new provider work or authority was introduced; existing unrelated human/native obligations and historical candidate verdicts retain their scope.

## Adopted draft Home amendment — 2026-10-11

[RFC-BPR-0067](RFC-BPR-0067-home-draft-pull-requests.md) extends Home row anatomy with a compact neutral outlined Draft chip before identity/title and draft-first accessible wording. It carries last accepted exact-authority metadata through bounded discovery, retained reads and recent history; unknown remains unknown and displays no chip. Accepted ready changes remove the chip, including matching queue/recent rows. Attention colours, sections, counts, enrollment, row actions and native controls retain their contracts. No additional request or full PR hydration is introduced. Historical Done cards, plan exits and RFC0032 A8 human/native obligations are unchanged; fresh evidence belongs to BPR-1389.

## Home waiting successor (RFC-BPR-0070)

[RFC-BPR-0070](RFC-BPR-0070-preserve-home-waiting.md) corrects the observations
consumed by Home: exact enrolled authorship, preserved pending requests, unmet
server review requirements and concurrent check/merge blockers. Authored waiting
placement and unread precedence remain as settled in RFC0066. Known blockers stay
visible under Hide quiet; bounded names, separate people/team counts and last-known
freshness extend existing native row anatomy. This successor adds bounded provider
reads and numeric-account-bound metadata retention; historical section rearrangement
and its evidence are unchanged. Historical human/native obligations are not waived.

## Owner amendment: My pull requests header and rail colour — 2026-10-15

The owner asked: "Can we add a header and rail color for my reviews on the
home". [[BPR-1528]] replaces this RFC's neutral section header with a tinted
header and rail in a fourth built-in Home tone, plum, for each of Light, Dark,
High Contrast Light and High Contrast Dark. Like Home's state tones it reads as
small text at 4.5:1 or better on its variant's base and surface and is neither
stored nor customisable. It marks the section rather than a state: rows keep
their own reason-word colours and marks, and membership, order, counts,
summaries, collapse and Group behaviour are unchanged. AC01–AC05 and their
evidence are unchanged; the owner's visual acceptance of the exact candidate
belongs to BPR-1528.

## Owner amendment: pull requests assigned to me — 2026-12-08

The owner reported: "There are PRs that were uploaded by a bot but assigned
to me. They don't show up on home at all. Assigned to me should either be its
own section or included in my PRs". Discovery searched only `author:` and
`user-review-requested:@me`, and dropped any authored row whose author was not
the viewer, so a bot's pull request assigned to the viewer was never found.

**Decision:** assigned pull requests join **My pull requests**; there is no
separate section. GitHub's assignee is the person responsible for a pull
request, which for a bot's is the only person, so the row asks the same
question this RFC's section answers: what must I do to land it. It takes the
authored next move (RFC-BPR-0098) and the authored Waiting on others rule; its
sentence starts "Assigned to me." so authorship is never claimed. A sixth
section would add a header, rail colour, collapse bit and saved view state for
rows that behave exactly like My pull requests.

Precedence keeps one active row per exact identity: authored, then a direct
review request (Needs me, the more specific ask), then assignment. A pull
request the viewer authored and is assigned is found only by the authored
search. Unlike authorship, assignment hides none of the viewer's own reviews,
because an assignee may approve; while the code has moved since their review,
or their review is asked for again, the row says so instead of a next move,
still in My pull requests. Discovery adds a third bounded search,
`assignee:LOGIN -author:LOGIN`, for each group of saved repositories; the
[GitHub host notes](../architecture/github-host-implementation.md#personal-discovery-reads)
record why it is not folded into the authored search. AC01–AC05 and their
evidence are unchanged.
