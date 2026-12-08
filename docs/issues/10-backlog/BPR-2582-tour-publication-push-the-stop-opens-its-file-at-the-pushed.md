---
schema: "implement-rfc.card.v1"
id: "BPR-2582"
title: "Tour publication push: the stop opens its file at the pushed head (Windows flake)"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"reservation": "docs/issues/_reservations/BPR-2580--BPR-2584--84c2c990fab7.json", "origin": "full Windows suites on 2026-12-08, recorded on BPR-2525"}
---

# BPR-2582: Tour publication push: the stop opens its file at the pushed head (Windows flake)

## Finding

`application_review_tour_publication_push` failed "the stop opens its file at the pushed head" in one of two full Windows Release suites; it passed in the other and directly in BPR-2215. The evidence says nothing more.

## Acceptance

- The course prints which file and head the stop opened on failure; the cause is found and fixed; two full Windows suites pass.
