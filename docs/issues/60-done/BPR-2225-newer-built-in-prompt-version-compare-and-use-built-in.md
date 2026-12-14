---
schema: "implement-rfc.card.v1"
id: "BPR-2225"
title: "A shipped flow prompt or editable Feature says a newer built-in version exists, with Compare and Use built-in"
status: "Done"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2224"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2222--BPR-2226--052c4bca31ba.json","milestone":"M3","milestone_acceptance":"AC13","reconciled":"2026-12-07: the two editable Features (BPR-2264, BPR-2270) added; BPR-2264 left Compare for built-ins to this card","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
acceptance: [{"criterion":"AC13","outcome":"pass","revision":"36ff8b194274d4718a663a6a5d8fe2c1276c7a1c","evidence":{"kind":"command","detail":"The Qt prompt page, SQLite configuration, prompt results and Settings checks covered edited, untouched, contract-only and disabled cases, Compare, Use built-in and Undo reset. Both comparison samples were accepted."}},{"criterion":"AC09","outcome":"pass","revision":"36ff8b194274d4718a663a6a5d8fe2c1276c7a1c","evidence":{"kind":"observation","detail":"Owner accepted the keyboard comparisons for a saved flow and disabled Comment labels in 886ae5faac53b31605c4f3d0355fb196. This covers the comparison part of AC09."}}]
---

# A shipped flow prompt or editable Feature says a newer built-in version exists, with Compare and Use built-in

RFC-BPR-0129 milestone M3 ([RFC](../../rfcs/RFC-BPR-0129-prompts-declare-a-result-and-features.md)).

## Today

Suggested prompts have RFC-BPR-0125's Outdated flag and Compare
(`prompt_set_entry::Outdated`). The built-in prompts and the two editable
Features have versions (`writing_hook_version_of`, e.g. `writing-style-v1`)
and the import preview names the version an override was written against
(`record_written_against`), but Settings › Prompts shows no flag and no
Compare for them ([[BPR-2264]], "Left out").

## Scope

- **Extend the existing flag.** Extend the Outdated flag and Compare to the
  `flow.*` prompts of [[BPR-2224]] and to the editable Features
  (`writing-style`, `comment-labels`). It reads A newer built-in version
  exists, with Compare and Use built-in. A `comment-labels` override that
  is blank (turned off) is an edit like any other.
- **Updates.** Untouched prompts and Features take the new text silently. A
  contract revision raises no flag.
- **Amendment.** Record the RFC-BPR-0125 amendment for this part.
- **Design.** If Compare's presentation is new since [[BPR-2223]]'s look,
  load `frontend-design:frontend-design` and file an owner look.

## Acceptance

RFC-BPR-0129 AC13, for the flow prompts and the editable Features.

## Implementation and verification on 2026-12-13

At `36ff8b194` an edited flow prompt or Feature keeps its saved text
across a newer shipped text revision. Compare names both versions and
shows them read-only. Use built-in replaces the edit on request and
Undo reset restores it. A blank Comment labels override stays off.
The comparison checks revisions within the same prompt family. A new
contract alone raises no flag. An untouched prompt follows the current
guidance. The RFC-BPR-0125 amendment records these rules.

I used `frontend-design:frontend-design` for the Qt work. The ten
focused checks passed, including the keyboard course, Settings at
both scales, registration, agent configuration and the composition
source inventory. I inspected the two offscreen comparisons after
filtering the list and scrolling the selected row into view.

AC13 has automated evidence. At handoff AC09 still needed the two owner decisions
on `compare-flow` and `compare-labels`. Both frozen launchers passed
their checks. The samples are disposable and require no model calls.

Session `886ae5faac53b31605c4f3d0355fb196` opened at sequence 6.
Its external state is `/Users/jaeger/.attended-review-state/bpr-versions-20261213.HtMIT9kB/versions/state`.

## Additional local checks on 2026-12-13

`qt_prompts_page`
passed at `0cc4db059` with jitter seed 2568, time scale 3, two
contenders and font stretch 125. The first run changed revision while
testing. The repeat kept the same inputs throughout. The original decisions are recorded below.

## Owner decisions on 2026-12-13

The owner accepted the following on `36ff8b194` in session
`886ae5faac53b31605c4f3d0355fb196`. I verified the decisions against the
reviewed content and fingerprints at sequence 11. Review ended
at sequence 12. The server stopped and the protected paths were
released.

- `compare-flow` accepted in `577624a2-31a0-4775-bd62-5170d3af9e4f`.
- `compare-labels` accepted in `453bbf86-a650-4fd4-a00c-0df04e794404`.

The owner verified both the flow reset and the disabled Comment
labels comparison. The keyboard, naming and comparison checks on
this card establish the Compare part of AC09 and complete AC13.
