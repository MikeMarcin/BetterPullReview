---
schema: "implement-rfc.card.v1"
id: "BPR-2468"
title: "Open a GitHub CLI pull request with its embedded base repository"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2468--BPR-2468--798034a27dd3.json","related_rfcs":["RFC-BPR-0002","RFC-BPR-0015"]}
acceptance: []
---

# Open a GitHub CLI pull request with its embedded base repository

A foreground read through the GitHub CLI fetches the repository and the pull
request separately before it can show the overview. An exact pull request
response can already carry the full base repository, including its size.

## Acceptance

- A complete base repository on an authenticated CLI read saves one API call
  before the first overview and produces the same validated snapshot.
- A partial base repository can use the repository endpoint. Forks use the
  base repository. Conflicting identities, incomplete pages and cancellation
  cannot publish an invalid overview or an accepted snapshot.
- Exercise the CLI path, pagination, and the existing native read order with
  bounded fixtures and record the observed request counts.
