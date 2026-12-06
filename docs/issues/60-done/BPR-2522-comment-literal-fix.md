---
schema: "implement-rfc.card.v1"
id: "BPR-2522"
title: "Move the comment-stripping and line-comment rules to the lexer's true views"
status: "Done"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2521"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"comment-literal-fix","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC06"]}
acceptance: [{"criterion": "AC06", "outcome": "pass", "revision": "b48485e34", "evidence": {"kind": "command", "detail": "macOS part. The runner (worker, surface, environment), kept-runner, Qt shadowed-member, desktop notification and SQLite ADD COLUMN rules read the engine's code_compact, bare and code views through Gate.view; strip_block_comments and code_compact left the gate and survive only as the BPR_BOUNDARY_CHECKER=legacy-views control. Recorded difference on the current tree resolved: both gates 0 violations before and after, 98,692 traced pattern checks identical; texts differ in 66 kept-runner, 13 Qt and 143 notification files, every one with a named cause (docs/verification/RFC-BPR-0135-comment-literal/tree.json); the RFC's six unterminated-/* sources and 64 //-in-literal files recount the same and are no longer read through the script's text; nothing uncovered. CommentAndLiteralViewTests (/* in a string, unterminated comment, // in a string, raw strings, digit separators): pass on the views (architecture_boundary_tests.py, 185 OK, 145.7 s, no rule-coverage finding) and fail under legacy-views (16 failing subcases, all five tests), required by architecture_boundary_entry_contract (verify_architecture_boundaries_tests.py, 5 OK). CTest core-only: 10 boundary, dialect, floor, documentation and isolation rows passed. The CMake dialect stays: every rule still matches with it. Off-Mac runs: BPR-2523."}}]
---

# BPR-2522: Move the comment-stripping and line-comment rules to the lexer's true views

Part of [RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md); milestone `comment-literal-fix` of the [plan](../../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md).

## Scope

As its own change after the switch: the three comment-stripping rules and the line-comment rules use the lexer's true views; record exactly what changes on the current tree and in the contract, triage what it uncovers, add contract cases for a `/*` inside a string, an unterminated comment, `//` inside a string, raw strings and digit separators (pass on the true views, fail against the legacy views); remove legacy views nothing uses and the translator once no rule needs it. Raw-text rules stay raw.

## Acceptance

This card carries the parts of these RFC criteria that its scope delivers; the closeout card records each criterion whole.

- **AC06:** After [The comment and literal fix](#the-comment-and-literal-fix),
  its recorded difference on the current tree is resolved. Contract cases for a
  `/*` inside a string, an unterminated comment, `//` inside a string, raw
  strings and digit separators pass, and fail against the legacy views.
