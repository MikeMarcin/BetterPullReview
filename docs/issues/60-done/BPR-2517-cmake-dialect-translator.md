---
schema: "implement-rfc.card.v1"
id: "BPR-2517"
title: "Translate CMake-dialect patterns to Python re against vectors from the real cmake"
status: "Done"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2516"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"faithful-port","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC02"]}
acceptance: [{"criterion":"AC02","outcome":"pass","revision":"2bc67bf753f2229673923a45f0498b4c9e8ccfa1","evidence":{"kind":"command","detail":"Translator part of AC02 only (the equality record is BPR-2519). python3 tests/scripts/generate_cmake_dialect_vectors.py --check: 'vectors match cmake version 4.4.4' (89 vectors written by cmake -P: ^ again where the previous non-empty match ended, empty-match stepping, newline-matching . and [^x], end-only $, literal { }, literal backslash in brackets, Spencer ranges, ; list splitting with bracket nesting and \\;, the message override's JOIN of ${ARGN}, file(STRINGS), STRIP, TOUPPER and the legacy bpr_strip_block_comments). python3 tests/scripts/cmake_dialect_tests.py: Ran 6 tests OK, every vector reproduced with the prefilter on and off."}}]
---

# BPR-2517: Translate CMake-dialect patterns to Python re against vectors from the real cmake

Part of [RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md); milestone `faithful-port` of the [plan](../../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md).

## Scope

BPR-side translator from CMake regex dialect into Python `re` (`.` and `[^x]` match a newline, `$` only at end of input, `{` literal, backslash literal inside `[...]`), emulation of `^` matching again at every search position and of CMake's `;` list splitting wherever a rule depends on them, and the legacy comment-stripping views. Test vectors are produced by running the real `cmake` and committed; the translator is checked against them.

## Acceptance

This card carries the parts of these RFC criteria that its scope delivers; the closeout card records each criterion whole.

- **AC02:** The equality record shows identical violation sets from both
  checkers for every case of both contracts and for each of the 40 history
  commits. The only exceptions are D1–D4, each named with its recognising
  check. The same comparison with the prefilter off is also identical.
