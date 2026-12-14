---
schema: "implement-rfc.card.v1"
id: "BPR-2229"
title: "A self-describing prompt export, and an import that checks before it writes"
status: "In Progress"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2224", "BPR-2149"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2229--BPR-2230--95323aae2ed0.json","milestone":"M2","milestone_acceptance":"AC18-AC20","reconciled":"2026-12-07: BPR-2149 is done (the prompt pack rides Profile Settings); the version is the next Profile Settings version, Q7 decides older files","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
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
