---
schema: "implement-rfc.card.v1"
id: "BPR-2473"
title: "Reuse the verified GitHub CLI account within a Home read"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2473--BPR-2474--48a5b05a99d7.json"}
acceptance: [{"criterion":"AC-1","outcome":"pass","revision":"0ac61123c","evidence":{"kind":"command","detail":"The GitHub.com and GHES contracts count one named credential and one viewer per Home operation, followed by one API call per search, batch or detail page. Ten live paired searches saved a median 1037 ms."}},{"criterion":"AC-2","outcome":"pass","revision":"0ac61123c","evidence":{"kind":"command","detail":"The transport tests rejected a wrong viewer, changed session, foreign repository, unrelated operation and an out-of-batch PR. Cancellation launched nothing and unverified transports kept their pre/post checks."}},{"criterion":"AC-3","outcome":"pass","revision":"0ac61123c","evidence":{"kind":"command","detail":"The native and CLI Home waiting and open-feedback public paths, the pager and the provider passed. Seven live comparisons for first PR metadata measured a median 579 ms saving from connection qualification."}}]
---

# Reuse the verified GitHub CLI account within a Home read

Each Home discovery operation already verifies its named credential. Reuse
that result on its own read pages and count the account lookups alongside
the searches and other data requests.

## Acceptance

- Home reads using a fixed, verified credential avoid duplicate account requests.
- Account changes, cancellation and transports without an immutable verified credential keep their existing checks.
- Exercise stored rows, discovery searches and foreground PR opening during a refresh.

## Verification

The GitHub.com and Enterprise CLI contracts run the actual read transport
against a counting process fixture. Personal discovery previously did a
`/user` lookup on entering the operation, then another before and after each
successful data request. Now each authored search, requested search and
retained batch acquires one named credential, verifies it once, and reuses
that credential for its pages. A second page, including a PR in another
named saved repository, adds just its own API request. A one-page search
takes three child processes after sign-in. Before this and [[BPR-2472]] it
took ten. An unverified transport still brackets its reads. Wrong account,
host/session, unrelated operations, foreign repositories, out-of-batch PRs
and cancelled reads are covered by the transport tests.

Ten alternating live pairs on macOS searched only `MikeMarcin/BPR-Test`. Both
paths used an already qualified CLI. Bracketing the same successful Home
search took a median 2609 ms. Verifying its credential once took 1522 ms.
All ten pairs improved, with a median paired saving of 1037 ms. This
isolates the two extra account round trips.

The foreground PR pager already reuses its verified credential. For the first
PR metadata response, [[BPR-2472]] removes the five local setup children,
leaving the credential lookup, the viewer and the PR itself. Seven alternating
live pairs on `MikeMarcin/BPR-Test#43` compared repeating the local checks
with an already qualified connection. Retrieval took a median 1750 and
1203 ms respectively. Every pair improved, with a median paired saving of
579 ms. The Home and PR timings cover data retrieval during local builds.

`github_provider`, `gh_cli_transport` and `github_paged_read` passed. The
offscreen CLI and native Home waiting and open-feedback courses passed. Home
opened two different PRs while discovery refreshed, with zero standalone
repository lookups.
