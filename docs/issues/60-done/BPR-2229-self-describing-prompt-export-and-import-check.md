---
schema: "implement-rfc.card.v1"
id: "BPR-2229"
title: "A self-describing prompt export, and an import that checks before it writes"
status: "Done"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2224", "BPR-2149"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2229--BPR-2230--95323aae2ed0.json","milestone":"M2","milestone_acceptance":"AC18-AC20","reconciled":"2026-12-07: BPR-2149 is done (the prompt pack rides Profile Settings); the version is the next Profile Settings version, Q7 decides older files","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
acceptance: [{"criterion":"AC18","outcome":"pass","revision":"652022120eaafdc196022eee181ecac1355fac78","evidence":{"kind":"observation","detail":"Core checked catalog coverage, rules and equal decisions after removing or changing the guide. Owner accepted catalog in 8c9c84e826d47de569ec7d93584e534f on the reviewed revision. See the card for the decision ID."}},{"criterion":"AC19","outcome":"pass","revision":"652022120eaafdc196022eee181ecac1355fac78","evidence":{"kind":"observation","detail":"The verbatim example imported and sent its declared Feature contract. Owner accepted example in 8c9c84e826d47de569ec7d93584e534f on the reviewed revision. See the card for the decision ID."}},{"criterion":"AC20","outcome":"pass","revision":"652022120eaafdc196022eee181ecac1355fac78","evidence":{"kind":"observation","detail":"The mixed example reported all five refusals with reasons. Preview and Cancel preserved the full profile. Confirm wrote one change and one addition. Owner accepted preview in 8c9c84e826d47de569ec7d93584e534f on the reviewed revision. See the card for the decision ID."}}]
---

# A self-describing prompt export, and an import that checks before it writes

RFC-BPR-0129 milestone M2 ([RFC](../../rfcs/RFC-BPR-0129-prompts-declare-a-result-and-features.md), "A self-describing export, and an
import check"; owner decision 2026-11-16). This card is separate from
[[BPR-2224]] because it needs a person's own prompts in the file, which
RFC-BPR-0125's [[BPR-2149]] added to the Profile Settings file as a prompt
pack (done, 2026-11-18). The dependency is functional, not for
compatibility: most refusal reasons (an unknown Result, a forbidden
placement) arise only on a person's own prompts.

Since this card was written, Profile Settings reached version 5 and gained
an import preview of its own ([[BPR-2283]], [[BPR-2301]], [[BPR-2486]]).
"Version 2" below means the version [[BPR-2224]] introduces; the import check
extends that existing preview rather than adding a second one.

## Scope

- **The guide.** Core generates it from the catalog. It covers every
  Result and Feature with a one-line description, the placements, the
  Features each Result carries, the rules, and one worked example. It is
  written into every export as the top-level `guide` section of the
  version [[BPR-2224]] introduces. It names the editable Features
  (`writing-style`, `comment-labels`) as Features whose text the file may
  carry under `feature.*`, beside the immutable ones.
- **Import.** Import reads past the guide and acts on nothing in it. The import check
  decides in core whether each prompt is Add, Change or Refused, with the
  RFC's reasons. The import preview shows those decisions and writes
  nothing until the person confirms; Cancel writes nothing.
- **Amendment.** Record the second RFC-BPR-0107 amendment row.
- **Design.** The preview's per-prompt reasons are a surface the owner will
  look at. Load `frontend-design:frontend-design` and file an owner look
  (Fixture agent build, fresh short session, one Accept/Reject for each
  criterion).

## Acceptance

RFC-BPR-0129 AC18, AC19, AC20.

## Intended verification

- A core test comparing the guide with the catalog.
- Fixture files with the worked example and with each mistake, through the
  import preview.
- The same file with its guide edited or removed gives identical decisions.

## Implementation and review on 2026-12-13

At `652022120` the core builds the guide from the catalog. It lists the
14 Results and five Features, their placement and compatibility rules
and the worked example. Changing or removing the guide leaves every
decision unchanged. The example imports and sends the declared contract.
The amendment to RFC-BPR-0107 is recorded.

The seven focused tests passed, including `core_prompt_pack`,
`core_prompt_results`, `sqlite_prompt_pack_storage`, the configuration
dialog and the composed profile export. With
`tests/fixtures/agent-configuration/prompt-check.bprsettings` the preview
showed one addition, one change and five refusals with their reasons.
The full stored snapshot remained unchanged after Preview and Cancel.
Confirmation wrote exactly the two valid entries.

The frozen launcher passed its own check and opens the mixed preview
with the fixture agent. AC18, AC19 and AC20 have separate owner decisions
on `catalog`, `example` and `preview`.

Session `8c9c84e826d47de569ec7d93584e534f` opened at sequence 9.
Its external state is `/Users/jaeger/.attended-review-state/bpr-import-check-20261213.cCzNGRwh/prompt/state`.

## Additional local checks on 2026-12-13

`qt_agent_configuration_dialogs` and
`application_profile_settings_export_public_path`
passed at `0cc4db059` with jitter seed 2568, time scale 3, two
contenders and font stretch 125. The first run changed revision while
testing. The repeat kept the same inputs throughout. The original decisions are recorded below.

## Owner decisions on 2026-12-13

The owner accepted the following on `652022120` in session
`8c9c84e826d47de569ec7d93584e534f`. I verified the decisions against the
reviewed content and fingerprints at sequence 16. Review ended
at sequence 17. The server stopped and the protected paths were
released.

- `catalog` accepted in `09ce7317-cdcb-4a05-88d3-eca9c819501c`.
- `example` accepted in `f5fbbb59-02c0-48d5-b24a-32382b2f66ba`.
- `preview` accepted in `f756e69b-67ef-4ac9-9fca-0c8d1bf21d4c`.

AC18, AC19 and AC20 pass. The catalog and worked example are
generated from the checked configuration. The preview was judged on
the frozen build with the mixed file. The negative and positive
import cases used a temporary profile. The owner decisions cover
the guide, the example and the preview independently.
