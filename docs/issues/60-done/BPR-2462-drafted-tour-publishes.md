---
schema: "implement-rfc.card.v1"
id: "BPR-2462"
title: "A tour Draft Tour has just made publishes, and a refused stop says why"
status: "Done"
rfcs: []
depends_on: ["BPR-1900", "BPR-1979", "BPR-1992", "BPR-2014"]
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","defect":true,"mandate_revision":"v0-5-0-prerelease-targets-r1","revision":"1b9759171","reservation":"docs/issues/_reservations/BPR-2462--BPR-2462--8cb9b76892bc.json","origin":"owner, 2026-12-01, photo of the tour tab after Draft Tour on their own pull request (GHES 3.20.8): \"Why can't I publish a tour that was just drafted by the agent\"","related_rfcs":["RFC-BPR-0106","RFC-BPR-0039","RFC-BPR-0101"],"related_cards":["BPR-1900","BPR-1992","BPR-2014","BPR-2461"],"acceptance":["AC1","AC2","AC3","AC4","AC5"]}
acceptance: []
---

# BPR-2462: A tour Draft Tour has just made publishes, and a refused stop says why

## The owner's words

2026-12-01, a photo of the tour tab after Draft Tour on their own pull
request, likely on their GitHub Enterprise Server 3.20.8 host: a red banner
"This connection cannot publish this tour — Stops 1 to 4 need a source GitHub
can show, and this connection cannot provide it. Nothing was sent. No of four
stops can publish as they are." with Move those stops and Use another
connection. "Why can't I publish a tour that was just drafted by the agent".

## The cause

A stop Draft Tour proposes is a head path and lines
(`core::tour_stop_of`): `Destination` at the head the run read, mapping
`unavailable`, no `Original` and no blob. Publication decided a source was
available only when it named a blob (`core::publication_observation`:
`SourceAvailable = Blob.has_value()`), and `plan_tour_stop_repair` refused
every other source as `source_unavailable`. A blob came only from Use
selected lines in a local comparison, the "Lines confirmed" step
RFC-BPR-0106's Accept replaced ([[BPR-2014]]), so an accepted drafted stop
never had one. Every drafted stop was refused on every host, github.com and
GHES alike, with or without a linked clone. The blob is not sent to GitHub
(`staged_initial_request` drops it); GitHub resolves commit, path and lines
itself. The clone that lacked the pull request's base commit was a separate
fact. It only made things worse: with no local comparison the preview never
read the pull request's files either.

The banner also offered Use another connection for lines no connection
can show, and its count read "No of four stops".

## Change

- Core `review_tour_repair`: `tour_source_gap` and
  `tour_source_gap_of`. A source with no blob is one GitHub can show when it
  is head lines (right side, at the tour's current head) of a file the pull
  request has at that head, as GitHub listed its files, within the file's
  counted lines when counted. `plan_tour_stop_repair` plans such a stop like
  any other and reports why (`Gap`) when it cannot: no lines, files not read,
  lines outside the pull request at its head, an earlier head with no code
  kept, lines before the change not read.
- Application `tour_publication_refusal` and `tour_stops_that_publish`
  (`review_tour_projection.hpp`, `tour_publication_refusal.cpp`): the
  refusal banner per stop and cause. A stop needing an operation keeps "This
  connection cannot publish this tour" with Move and Use another connection.
  Stops GitHub cannot show read "GitHub cannot show these stops' lines" with
  why, and offer only Move. Files not yet read read "This tour cannot publish
  yet" with Preview again. The count reads "None of the four stops can
  publish as they are.", "One of four stops can publish as it is." and
  "The stop cannot publish as it is.".
- App `tour_publication_plan`: carries each stop's gap and builds the banner
  through the application; `tour_anchor_files_of` turns GitHub's file list
  into the files the core checks against. The window's preview observes them
  from GitHub even when the local comparison is unavailable (a linked clone
  without the pull request's commits). `bpr tour` publication passes them
  when its read is at the draft's head.
- Fixture agent: Draft Tour on the two-file reading pull request proposes
  two stops on its changed files.
- Courses: `test_drafted_tour_publication_public_path` (github.com reading
  fixture; GHES 3.18 contract over the same graph), registered with their
  network-isolation manifest entries; the Qt publication working test shows
  the source refusal's single Move and the unread files' Preview again.
- `application_review_round_trip_composition_contract`: the production
  application source digest is resealed with a note; mutation-branch digests
  unchanged.
- Docs: `docs/architecture/review-tours.md`, "Exact source and
  compatibility".

## Acceptance

- AC1. A stop Draft Tour proposes, accepted, plans as a native line comment
  and the tour assesses as one review with no blob anywhere
  (`core_review_tour_repair`, `drafted_stops_publish_from_their_head_lines`).
- AC2. A source GitHub cannot show is refused with its reason: files not
  read, a path or lines the pull request does not have at its head, a deleted
  file, an earlier head, base lines not read, no lines (same test).
- AC3. The refusal banner says why per stop. Use another connection is
  offered only for a needed operation; the count reads as English for none,
  one, some, all, past ten and a one-stop tour
  (`application_review_submission_application_host`, `refused_tours_say_why`;
  presented in `qt_review_tour_publication_working`).
- AC4. Through the window, on github.com and GHES fixtures, Draft Tour on the
  Fixture agent, Apply all, Accept and Preview show no banner and "All two
  stops go in one review."; Publish sends one COMMENT review with both stops
  at their drafted head lines (`application_drafted_tour_publication_github-com`,
  `application_drafted_tour_publication_ghes`).
- AC5. The existing publication rows keep their words and actions for an
  operation the connection lacks (`application_review_tour_publication_unsupported`
  and the other 13 `application_review_tour_publication_*` rows).

## Out of scope

- Re-pinning a drafted stop whose head moved after it was drafted. It is
  refused as "on an earlier head", and the author moves it.
- [[BPR-2461]]: Draft Tour's stop count and prompt.

## Evidence

Commit `1b9759171`.
