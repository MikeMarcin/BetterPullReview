# discuss-absorbs-threads-v1 live import

Imported 2026-12-08 at the owner's request: "Implement the RFC at
docs/rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md."
The draft (r9, observed at `6aed7acd3`) and its mockup were untracked in the
main checkout and are committed here unchanged: the draft under
[discuss-absorbs-threads-v1](discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md),
the mockup under [docs/design/discuss-absorbs-threads-v1](../../design/discuss-absorbs-threads-v1/README.md).

RFC base: `fbe8fae301394779ac5e6cf92645ca492f48cd00`, the main commit that
reserved the card IDs ([receipt](../../issues/_reservations/BPR-2576--BPR-2579--0deab1430d0d.json)).

## Mapping

| Draft | Live |
|---|---|
| RFC-DRAFT-0031 | [RFC-BPR-0146](../RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md) |
| DRAFT-0001 (Stage 1, One page) | [BPR-2576](../../issues/30-in-progress/BPR-2576-one-page-discuss-with-list-and-cards-layouts.md) |
| DRAFT-0002 (Stage 2, One bar) | [BPR-2577](../../issues/10-backlog/BPR-2577-one-bar-quick-filters-filters-menu-and-carry-over.md) |
| DRAFT-0003 (Stage 3, Every filter in both layouts) | [BPR-2578](../../issues/10-backlog/BPR-2578-every-filter-in-both-layouts.md) |
| DRAFT-0004 (closeout) | [BPR-2579](../../issues/10-backlog/BPR-2579-close-rfc-0146.md) |

The draft carried no cards. The importing implementer wrote one card per
stage and a closeout card, and an authored
[source plan](discuss-absorbs-threads-v1/milestone-plan.json) of three
milestones, one per stage, each ending in the owner's look as AC10 requires;
it was adopted with the standard helper and its
[id map](discuss-absorbs-threads-v1/id-map.json) as the
[live plan](../plans/discuss-absorbs-threads-v1/MILESTONES.md).

## Changes made at import

- Front matter: the live ID, `baseline`, `milestone_plan`; the draft's
  `revision` is folded into `origin.imported`. Status `Proposed`.
- `## Acceptance` is retitled `## Acceptance criteria`, the heading the
  documentation gate reads. The mockup link is rewritten for the RFC's new
  folder. A Delivery section
  names the cards and the plan. No requirement text changed.
- The Amendments to adopted text are applied by the milestones that build
  them and checked at closeout (AC09), not at import.

## Exclusions

None: the draft folder held one file and the mockup folder two.
