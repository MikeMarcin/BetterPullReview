---
schema: "implement-rfc.card.v1"
id: "BPR-2555"
title: "The babysitting grant and one rerun of a check"
status: "In Progress"
rfcs: ["RFC-BPR-0139"]
depends_on: ["BPR-2551", "BPR-2552", "BPR-2553"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC08","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0005-the-babysitting-grant-and-one-rerun-of-a-check.md"}
---

# The babysitting grant and one rerun of a check

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0139](../../rfcs/RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC08`, `AC09`, `AC10`.

The babysitting grant in the review-mutation host, beside the one-shot grant, bound to a pull request, an account and one act; its end with the option, babysitting or the account; the refusal of every other operation under it. Core's decision that a rerun is due and its once-per-check-per-commit memory. The rerun mutation in the GitHub adapter, read-before-send and read-back after a lost answer, as the auto-merge control does it. The option's three values and the grant's words in Babysitting options…. The log entry and the diagnostic event. Establish, do not assume: which provider request reruns the failed jobs of a check for a signed-in person, for GitHub Actions and for other check producers, on GitHub.com and GitHub Enterprise Server, and how the account's permission to use it is read beforehand. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for when a rerun is due. GitHub contract fixtures for the request, a refusal and a lost answer. Host tests that no act is sent when paused, stopped, ended or under a changed account, and that the never-list operations are refused under a babysitting grant. The live rerun of AC11 belongs to the closeout.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
