---
schema: "implement-rfc.card.v1"
id: "BPR-2230"
title: "bpr prompts check FILE: validate an exported prompt file before import"
status: "In Progress"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2229"]
priority: "P3"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2229--BPR-2230--95323aae2ed0.json","milestone":"M2","milestone_acceptance":"AC21","reconciled":"2026-12-07: unchanged; reviewed against BPR-2264, BPR-2270 and Profile Settings version 5","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
---

# bpr prompts check FILE: validate an exported prompt file before import

RFC-BPR-0129 ([RFC](../../rfcs/RFC-BPR-0129-prompts-declare-a-result-and-features.md)); optional, owner decision 2026-11-16. An agent
that edits an exported file runs this to learn what import would refuse.

## Scope

- `bpr prompts check FILE [--profile NAME]`, in the existing `bpr` CLI
  beside `bpr tour` and `bpr draft`.
- It prints [[BPR-2229]]'s core decisions and reasons for each prompt.
  Without `--profile` it checks against the catalog alone. With it, it
  also says Add or Change against that profile.
- It exits non-zero if any prompt would be refused. It writes nothing,
  either to the profile or to the file.

## Acceptance

RFC-BPR-0129 AC21.

## M2 implementation and verification on 2026-12-13

The shared importer now backs `bpr prompts check FILE`. Catalog checks
report Valid or Refused. With `--profile NAME` accepted prompts also
distinguish Add, Change and Unchanged. The profile reader uses a
private temporary snapshot of the registry and relevant settings.
It refuses a concurrent change or pending import. The snapshot reader
bounds each database and log file at 64 MiB.

All 14 focused checks passed on the Mac. The terminal course exercised
the registered `bpr` entry with the same mixed example as the dialog.
It saw the five matching reasons and exit 1. Keeping only the two valid
prompts gave exit 0. The named profile returned one Change and one Add.
An unknown profile and malformed input returned 2. The exported bytes,
profile files, modes and modification times stayed unchanged. The store
test found an already imported prompt unchanged and read a committed
edit still in the open writer's WAL without writing to it or its index.

The implementation is available for AC21. This card stays in Backlog
until the import review on [[BPR-2229]] is accepted.
