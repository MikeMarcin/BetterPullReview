---
schema: "implement-rfc.card.v1"
id: "BPR-2518"
title: "Port both gates' rules to scripts/architecture_boundaries with stable IDs and in-process contracts"
status: "Done"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2517"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"faithful-port","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC02","AC05"]}
acceptance: [{"criterion":"AC02","outcome":"pass","revision":"a60aef2226e7cdaa4089f490187b63d02a4d2ca1","evidence":{"kind":"command","detail":"Port part of AC02 only (the equality record is BPR-2519). Both gates ported (core 7 rules, architecture 173), messages the scripts'. BPR_BOUNDARY_CHECKER=python python3 tests/scripts/architecture_boundary_tests.py: Ran 170 of 170 tests, OK; default (cmake): Ran 170 of 170, OK. Core contract 15 OK in both modes. verify_architecture_boundaries.py --root . --gate architecture: 0 violations with and without --no-prefilter; --gate core: 0 violations. macOS only; Windows/Linux in BPR-2523."}},{"criterion":"AC05","outcome":"pass","revision":"a60aef2226e7cdaa4089f490187b63d02a4d2ca1","evidence":{"kind":"command","detail":"Contract part of AC05: with the architecture checker replaced by an empty rule set, three architecture contract cases report 17 failures (the contract fails). The fail-closed exits (unreadable file, rule exception, empty required scope, unevaluated rule) are the engine's, verified in BPR-2516; the port raises unreadable files to the engine (gate.UnreadableFile) rather than passing."}}]
---

# BPR-2518: Port both gates' rules to scripts/architecture_boundaries with stable IDs and in-process contracts

Part of [RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md); milestone `faithful-port` of the [plan](../../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md).

## Scope

Port every rule of `cmake/VerifyArchitectureBoundaries.cmake` and `cmake/VerifyCoreBoundary.cmake` into BPR's rule table under `scripts/architecture_boundaries/` (declared forms first, named procedural rules for the rest), each with a stable rule ID, its scope and view, and its existing message byte-identical. `run_check` in both contracts can build an in-memory tree and call the new checker in process with the same `returncode`/`stdout`/`stderr` shape; about five cases still start the command on a staged disk tree (exit codes, hash bytes, CRLF, missing root).

## Acceptance

This card carries the parts of these RFC criteria that its scope delivers; the closeout card records each criterion whole.

- **AC02:** The equality record shows identical violation sets from both
  checkers for every case of both contracts and for each of the 40 history
  commits. The only exceptions are D1–D4, each named with its recognising
  check. The same comparison with the prefilter off is also identical.

- **AC05:** These each make the gate exit non-zero and name the cause:
  - an unreadable file
  - an exception raised inside a rule
  - an empty required scope
  - a registered rule left unevaluated

  With the checker replaced by one that always passes,
  `architecture_boundary_contract` fails.
