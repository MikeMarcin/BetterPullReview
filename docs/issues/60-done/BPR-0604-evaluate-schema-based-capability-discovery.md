---
schema: "implement-rfc.card.v1"
id: "BPR-0604"
title: "Evaluate schema-based capability discovery"
status: "Done"
rfcs: ["RFC-BPR-0016"]
depends_on: ["BPR-0559"]
acceptance: [{"criterion":"AC1 root introspection projection versus nine parts","outcome":"pass","revision":"3c887020c","evidence":{"kind":"command","detail":"gh api graphql -i on api.github.com 2026-12-08: nine parts 185,564 bytes / 12,339 values / 9 serial requests / 5.60 s and 5.03 s; one __schema{types{...}} projection 1,570,380 bytes / 111,595 values / 1 request / 3.87 s and 3.93 s, no repetition-limit error; all 27 nine-part selections equal to the projection's types, order-independent; Python parse 45 ms, 10.3 MiB peak (proxy). Projection exceeds the 1 MiB and 50,000-value bounds."}},{"criterion":"AC2 primary point cost and secondary limits","outcome":"pass","revision":"3c887020c","evidence":{"kind":"command","detail":"rateLimit{cost} added to each document: every nine-part document costs 1 (9 total); projection costs 1. X-RateLimit-Resource graphql, remaining 4,980 after the run. 9 points is 0.18% of the 5,000-point hour; discovery is cached per capability snapshot (src/application/src/github_capability_cache.cpp)."}},{"criterion":"AC3 public schema freshness, caching, offline and GHES matching","outcome":"pass","revision":"3c887020c","evidence":{"kind":"command","detail":"curl docs.github.com/public/fpt/schema.docs.graphql: 200, 1,598,198-byte SDL with @docsCategory directives, Last-Modified Fri 04 Dec 2026, Cache-Control max-age=604800, no ETag; If-Modified-Since returned 304. GHES: only ghes-3.19 and ghes-3.20 schema.docs-enterprise.graphql exist, 3.14-3.18 404. Published schema is not the connected server's; neither proves mutation permission."}},{"criterion":"AC4 recommendation and tradeoffs","outcome":"pass","revision":"3c887020c","evidence":{"kind":"artifact","detail":"Card sections 'Evaluation 2026-12-08' and 'Recommendation': keep the nine-part plan; no implementation follow-up; docs/architecture/github-host-implementation.md updated to say the alternatives were measured and the plan kept."}}]
---

# Evaluate schema-based capability discovery

The owner explicitly keeps BPR-0559's nine-query repair for now and requests
later consideration of a schema-based method. This is an optional optimization,
not a prerequisite for that repair or RFC-BPR-0016's existing acceptance.
Do not implement it until this backlog work is selected.

## Question

Compare the current selected-type batch with root introspection and GitHub's
[official public schema download](https://docs.github.com/en/graphql/overview/public-schema).
`__schema { types { name } }` alone cannot replace the existing field, argument,
enum, input, payload, and wrapper checks. The current fixtures already derive
from the official schema; they did not model the live repetition policy.

## Acceptance

- Determine whether a complete root introspection projection avoids the live
  repetition limit while preserving every capability predicate. Compare actual
  response bytes, parse work, memory bounds, round trips and connection latency.
- Compare primary GraphQL point cost and secondary limits with the nine-part
  plan. GitHub documents a usual user allowance of 5,000 points/hour and a
  minimum one point per query; the actual nine-part live cost has not been
  measured. Use response metadata or an explicitly authorized measurement,
  rather than assuming request count equals primary point cost. Reference:
  [GitHub rate limits](https://docs.github.com/en/graphql/overview/rate-limits-and-query-limits-for-the-graphql-api).
- Evaluate download freshness, conditional retrieval and cache invalidation,
  offline/stale behavior, and exact GitHub.com versus supported GHES version
  matching. Distinguish a published schema from capabilities observed on the
  selected connected server; neither proves target mutation permission.
- Record a recommendation and tradeoffs, including retaining the current plan
  if alternatives are worse. Any implementation requires a bounded follow-up
  with regression checks for malformed/partial data, authority correlation,
  rate exhaustion and cancellation. Do not silently enlarge response limits,
  introduce unbounded schema retrieval, or promote stale/unverified facts.

## Status

Evaluated 2026-12-08 (below). Creating this card authorized no live calls;
the measurement used read-only introspection under the repository's live
GitHub testing rule. The current nine-query plan remains.

The later [[BPR-0605]] observation completed the nine-query capability course
successfully in about 6.49 seconds. This is one live sample, not a benchmark.
Its post-discovery UI showed 4,989/5,000 GraphQL points remaining, but there is
no pre-run baseline from which to attribute this batch's actual point cost.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Not started; the owner asked for this optional evaluation (2026-09) and the nine-query plan still stands. No commit names it.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Evaluation 2026-12-08

Measured against api.github.com on 2026-12-08 through the owner's `gh`
(`gh api graphql -i`, read-only introspection, no repository touched, 20 points
spent in all and `X-RateLimit-Remaining` 4,980 afterwards). Each document was
sent twice, once plain and once with `rateLimit{cost}` added to read the
server's own cost. The nine documents are the exact
`graphql_documents` strings in `src/adapters/github/src/github_capability_probe.cpp`
at `3c887020c`. Times include one `gh` process start per request, so they
overstate the nine-part plan, whose transport reuses its connection; the
[[BPR-0605]] in-app course took about 6.49 s.

| Plan | Requests | Primary cost (server `rateLimit.cost`) | Response bytes | JSON values | Wall time |
|---|---|---|---|---|---|
| Nine-part `__type` plan | 9 serial | 1 per part, 9 total | 185,564 | 12,339 | 5.60 s and 5.03 s |
| One `__schema{types{…}}` projection | 1 | 1 | 1,570,380 | 111,595 | 3.87 s and 3.93 s |
| Public schema download (`docs.github.com/public/fpt/schema.docs.graphql`) | 1, not the API | 0 | 1,598,198 SDL | needs an SDL parser | 0.18 s from the CDN |

The projection (`__schema{queryType mutationType types{kind name
fields(includeDeprecated:true){name args{name defaultValue type} type}
inputFields enumValues(includeDeprecated:true) interfaces possibleTypes}}`,
same two-level `TypeRef`) selects each limited collection once, so it does not
meet the repetition limit, and it preserves every predicate: all 27 selections
of the nine responses compared equal, order-independently, with the projection's
type of the same name (1,900 types). Python's parser read it in 45 ms with a
10.3 MiB peak, a proxy only, not Glaze.

Findings:

- **Projection.** It saves eight round trips and eight points, but it is 8.5
  times the bytes and 9 times the values. It exceeds both the 1 MiB aggregate
  body ceiling and the 50,000-value bound, so adopting it means raising both
  by more than half again and growing with every GitHub schema release, the
  enlargement this card forbids doing silently. The single request is slower
  than any one part (about 3.9 s against 0.45 to 1.3 s) and the saving in
  total time is about 1.1 to 1.7 s in this sample.
- **Public schema.** It costs no API points and supports conditional retrieval
  (`If-Modified-Since` returned 304; `Last-Modified: Fri, 04 Dec 2026`,
  `Cache-Control: max-age=604800`, no ETag observed). But it is SDL carrying
  docs-only directives (`@docsCategory`), so using it needs a GraphQL SDL
  parser, a general-purpose parser that `src/core/AGENTS.md` sends to the owner
  first. It describes the published GitHub.com schema, not the connected server;
  for GHES only the currently supported releases are published
  (`/public/ghes-3.19/` and `/ghes-3.20/schema.docs-enterprise.graphql` exist;
  3.14 to 3.18 return 404), so an older server has no file. A stale or offline
  copy could only ever be a hint, never promoted to `Supported`.
- **Neither** proves the account may mutate a target; both establish only schema
  shape, like the current plan.
- **Primary cost.** Nine points per discovery is 0.18% of the usual 5,000-point
  hour. Discovery runs per capability snapshot (profile, host, account, server
  facts, probe revision), not per read, so this is not a budget problem.
  Secondary limits are not approached by nine serial requests.
- Nine is already the minimum for the `__type` approach: the plan needs 17
  `fields` selections and the repetition limit allows two per document.

## Recommendation

Keep the nine-part plan. Neither alternative is worth its cost: the projection
trades eight points and about a second and a half for a schema-sized response
that breaks the existing bounds and grows with GitHub's schema, and the public
schema adds a new parser, a freshness/cache system and a GHES coverage gap while
still not observing the connected server. Nothing here is an owner decision:
the owner kept the nine-part repair, and this evaluation finds no reason to
reopen it. No implementation follow-up is opened. If point budget ever matters,
the cheaper lever is caching the capability snapshot longer, not changing the
probe.
