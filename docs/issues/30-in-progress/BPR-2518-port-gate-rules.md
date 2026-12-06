---
schema: "implement-rfc.card.v1"
id: "BPR-2518"
title: "Port both gates' rules to scripts/architecture_boundaries with stable IDs and in-process contracts"
status: "In Progress"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2517"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"faithful-port","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC02","AC05"]}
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
