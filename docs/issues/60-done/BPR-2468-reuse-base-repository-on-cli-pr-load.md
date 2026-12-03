---
schema: "implement-rfc.card.v1"
id: "BPR-2468"
title: "Open a GitHub CLI pull request with its embedded base repository"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2468--BPR-2468--798034a27dd3.json","related_rfcs":["RFC-BPR-0002","RFC-BPR-0015"]}
acceptance: [{"criterion":"AC-1","outcome":"pass","revision":"8a4ac5d0a6a2","evidence":{"kind":"command","detail":"github_paged_read compared complete paginated fork snapshots on GitHub.com and GHES 3.18. The CLI overview took one metadata response and the whole load saved one API call. Three read-only gh api samples on BPR-Test #1 gave median metadata times of 523 ms and 1066 ms for one and two calls."}},{"criterion":"AC-2","outcome":"pass","revision":"8a4ac5d0a6a2","evidence":{"kind":"command","detail":"github_paged_read verified missing size and null default branch fallbacks, distinct fork head, conflict with the fallback repository ID, conflicting name, changed expected ID, non-singleton responses and cancellation. github_provider and gh_cli_transport passed the observed-account and scoped-credential checks."}},{"criterion":"AC-3","outcome":"pass","revision":"8a4ac5d0a6a2","evidence":{"kind":"command","detail":"application_home_open_feedback_cli_public_path opened two PRs across concurrent Home refreshes and recorded zero GetRepository requests. The native Home, CLI Home waiting, inline CLI publish consent, remembered connection and progressive opening public paths passed."}}]
---

# Open a GitHub CLI pull request with its embedded base repository

The GitHub CLI previously fetched the repository and the pull request
separately before showing the overview. A pull request response can carry
the full base repository, including its size.

## Acceptance

- A complete base repository on an authenticated CLI read saves one API call
  before the first overview and produces the same validated snapshot.
- A partial base repository can use the repository endpoint. Forks use the
  base repository. Conflicting identities, incomplete pages and cancellation
  cannot publish an invalid overview or an accepted snapshot.
- Exercise the CLI path, pagination, and the existing native read order with
  bounded fixtures and record the observed request counts.

## Verification

`github_paged_read` compares complete snapshots for the same fork PR on
GitHub.com and GHES 3.18 fixtures. With full base metadata the overview
arrives after one API response, down from two. The file list and the accepted
snapshot also save one request. A missing size or null default branch triggers
one repository lookup and recovers the same snapshot. The tests reject a
conflicting base name, a different numeric ID on fallback or refresh, and a
non-singleton response. Cancellation during the PR read stops the fallback. The request-count assertion failed against the original loader.

`github_provider` exercises the observed CLI account lease through the public
provider. The files request follows the first metadata response. Its private
viewer checks stay outside the progress count. `gh_cli_transport` covers the
process dispatch and the checked foreground PR credential.

The offscreen Home CLI course opened two different PRs while discovery
refreshed, with zero standalone repository requests across both opens.
The native Home, progressive loading, remembered connection, Home waiting
and inline CLI publication-consent courses also passed. The architecture
boundary, documentation and changed-file format and tidy checks passed.

The separate production application source-manifest check reported digest
`e886223e` against pin `3dae3cbd` on both the unchanged baseline
(`8caedf8a1`) and this change. The provider and mutation-host inventory
check passed.

On 2026-12-02, a read-only check on `MikeMarcin/BPR-Test#1` found matching
repository IDs, node IDs, names, owners, visibility, default branches and sizes
in the PR and repository responses. Three interleaved measurements of those
`gh api` commands took 1407, 961 and 1066 ms for the two-call sequence and
496, 523 and 554 ms for the single PR call. The respective medians were 1066
and 523 ms. These measurements cover metadata retrieval only.
