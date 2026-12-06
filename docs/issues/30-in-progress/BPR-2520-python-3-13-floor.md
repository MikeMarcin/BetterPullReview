---
schema: "implement-rfc.card.v1"
id: "BPR-2520"
title: "Move the Python floor to 3.13"
status: "In Progress"
rfcs: ["RFC-BPR-0135"]
depends_on: ["BPR-2516"]
priority: "P2"
platforms: ["mac","win","linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2516--BPR-2524--d2662f2da8f4.json","milestone_plan":{"id":"architecture-gates-python-checker-v1","path":"docs/rfcs/plans/architecture-gates-python-checker-v1/milestone-plan.json"},"milestone":"python-3-13-floor","origin":"imported 2026-12-06 from RFC-DRAFT-0001-architecture-gates-python-checker.md","criteria":["AC08"]}
---

# BPR-2520: Move the Python floor to 3.13

Part of [RFC-BPR-0135](../../rfcs/RFC-BPR-0135-architecture-gates-python-checker.md); milestone `python-3-13-floor` of the [plan](../../rfcs/plans/architecture-gates-python-checker-v1/MILESTONES.md).

## Scope

Confirm and record the Windows release host's and the WSL2 guest's interpreter versions first. Then `BPR_PYTHON_MINIMUM_VERSION` becomes 3.13, `MINIMUM_PYTHON` in the documentation gate and its tests and every new entry point moves to `(3, 13)`, a 3.12 interpreter is refused with the required version, the version found, its path and exit 2, and every live 3.10 requirement in development docs and `AGENTS.md` becomes 3.13 with install guidance for Debian 12 and Ubuntu 24.04 contributors.

## Acceptance

This card carries the parts of these RFC criteria that its scope delivers; the closeout card records each criterion whole.

- **AC08:** `MINIMUM_PYTHON` and `BPR_PYTHON_MINIMUM_VERSION` say 3.13.
  - A 3.12 interpreter is refused with the required version, the version found
    and its path, and exit 2, by the documentation gate and by the checker.
  - The Windows and WSL2 interpreter versions are recorded.
  - No live document states a 3.10 requirement.
