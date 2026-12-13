---
schema: "implement-rfc.card.v1"
id: "BPR-2543"
title: "Team reviewers: request and remove a team's review"
status: "Done"
rfcs: []
depends_on: ["BPR-1809"]
priority: "P3"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2543--BPR-2543--6c9b6098060a.json","kind":"feature","found_by":"split from BPR-1809, 2026-12-07","related_cards":["BPR-1809","BPR-1804"],"milestone_plan":{"id":"bpr-2543-team-reviewers","path":"docs/rfcs/plans/bpr-2543-team-reviewers/milestone-plan.json"}}
acceptance: [{"criterion":"1. Team request and removal","outcome":"pass","revision":"6f2aaf6f5457f2cc4bf141e793e36b3575e31fa5","evidence":{"kind":"command","command":"ctest --preset dev --output-on-failure -R '^(core_reviewer_request|github_mutation_contract|live_review_mutation_provider|gh_cli_transport|native_https_transport_fixture|application_pull_request_overview|qt_pull_request_overview_page)$'","detail":"Passed. REST paths on both servers, qualified roster, no duplicate dispatch, removal with empty reviewers and a single team slug, and identity checks."}},{"criterion":"2. Application public path","outcome":"pass","revision":"6f2aaf6f5457f2cc4bf141e793e36b3575e31fa5","evidence":{"kind":"command","command":"ctest --preset dev --output-on-failure -R '^(application_reviewer_request_contract)$'","detail":"TEAM_REVIEW_OK followed keyboard search, request, pending and confirmed group rows and the team removal in People on both server fixtures."}},{"criterion":"3. Fixture-only evidence boundary","outcome":"pass","revision":"6f2aaf6f5457f2cc4bf141e793e36b3575e31fa5","evidence":{"kind":"observation","detail":"Only a personal repository is designated. No organization test was run or credited. The card records the required fixture-only boundary."}}]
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

## Verification on 2026-12-13

The integration pass on `6f2aaf6f5457f2cc4bf141e793e36b3575e31fa5` passed 15 of 15 tests.
The picker lists a team's existing request without reading the directory.
Search for `octo-org/tools` to list matching teams. A search refusal for
insufficient scope explains the additional access. Ordinary token setup
asks for repository access only.

The REST tests cover the qualified identity, same-named login, a replaced
team, validation before dispatch, an ambiguous answer and read-back
without a second write. The native loopback fixture received a POST and
DELETE with bodies. The CLI fixture checked their exact input. The public
application course used both the github.com and GHES fixtures.

The designated BPR-Test repository is owned by a user. No organization
repository has been designated. These are fixture results only. No live
organization access or writes were attempted.
