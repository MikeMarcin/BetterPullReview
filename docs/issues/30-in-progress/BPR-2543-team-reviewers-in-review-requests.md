---
schema: "implement-rfc.card.v1"
id: "BPR-2543"
title: "Team reviewers: request and remove a team's review"
status: "In Progress"
rfcs: []
depends_on: ["BPR-1809"]
priority: "P3"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2543--BPR-2543--6c9b6098060a.json","kind":"feature","found_by":"split from BPR-1809, 2026-12-07","related_cards":["BPR-1809","BPR-1804"]}
---

# BPR-2543: Team reviewers: request and remove a team's review

## Context

BPR-1809 built requesting and removing a person's review request. Its team
parts (RF01, RF02 and RF04 for teams) were not started: a team review request
needs an organization repository and the `read:org` scope, and the designated
live target MikeMarcin/BPR-Test is a user repository.

## Scope

- Core: a team in People and the picker (`team_reviewers` in the REST body,
  `org/slug` identity), with the same observe-then-write-once rule as people.
- Adapter: `team_reviewers` in the request and removal bodies on both
  connections and both servers.
- Qt: People and the picker show a team's request and offer Remove.
- The sign-in asks for `read:org` only when listing teams needs it.

## Acceptance

1. Core and contract tests cover requesting and removing a team on github.com
   and GHES fixtures.
2. A public-path fixture course requests and removes a team.
3. A live course needs an organization repository the owner designates; until
   one exists the card records fixture evidence only.
