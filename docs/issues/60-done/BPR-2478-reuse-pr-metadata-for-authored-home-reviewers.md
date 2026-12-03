---
schema: "implement-rfc.card.v1"
id: "BPR-2478"
title: "Use the PR metadata already read for authored Home reviewers"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2477--BPR-2478--8aa23dcdd92d.json"}
acceptance: [{"criterion":"AC-1","outcome":"pass","revision":"0f45e4082","evidence":{"kind":"command","detail":"The GitHub.com and Enterprise ten-row cases made one search, ten PR metadata reads and zero dedicated reviewer reads. The complete UI fixture saved two requests on its two authored rows."}},{"criterion":"AC-2","outcome":"pass","revision":"0f45e4082","evidence":{"kind":"command","detail":"The paged reader verified missing, partial, wrong-PR, wrong-repository and oversized roster fallbacks, direct membership, limits and authentication. Retained and requested rows and their waiting facts passed the Home public paths."}},{"criterion":"AC-3","outcome":"pass","revision":"0f45e4082","evidence":{"kind":"command","detail":"The fixtures compared full row equality between the two sources. Seven final alternating live pairs on the designated PR reduced seven data requests to six each time, with variable elapsed times. Native and CLI offscreen discovery passed."}}]
---

# Use the PR metadata already read for authored Home reviewers

## Acceptance

- A new authored Home row with complete, matching PR metadata needs no dedicated reviewer request and keeps its reviewer count.
- Preserve direct-request discovery, bounds, unavailable summaries and the complete roster fallback when embedded data is unusable.
- Verify data equality and request counts through the Home discovery path.

## Verification

The same singleton PR read now supplies the authored row's reviewer arrays,
change counts and waiting summary. Home indexes the document once. The count
includes requested users and teams, including a known zero when both arrays
are empty. The roster must come from the expected host, base repository, and
PR number. Missing fields, malformed entries, oversized arrays and incomplete
responses take the dedicated roster path. Direct review requests still verify
membership before reading a summary.

The GitHub.com and Enterprise transport fixtures return the same ten Home
rows from the embedded and fallback rosters, including mixed and empty
rosters. With metadata that supplies the lists, one search and ten metadata
reads suffice. The fallback needs ten more reviewer reads. The other
contract cases cover malformed and foreign responses, exhausted summary
budgets, oversized rosters, cancellation, authentication and rate limits.

The live macOS CLI comparison used the actual BPR-Test authored search,
restricting its returned rows to PR 43 inside the measurement so every run
enriched the same single row. The scoped account operation, API calls,
response validation, waiting and change summaries ran through the production
reader. The previous build made seven data requests and the new build made
six. Both returned the same reviewer count.

Seven alternating live pairs on the final reader had medians of 4.88 and
4.73 seconds. Three of seven individual pairs were faster, with a median
paired change of 83 ms slower. An earlier seven-pair run of the same wire
change was faster in six pairs. The request saving held in every pair;
these samples do not establish a consistent end-to-end latency gain for Home.

The offscreen native and CLI Home courses populated the same three queue
rows using six data requests instead of eight. A second refresh reused the
two matching retained rows. The fallback for the recorded PR read its
metadata, reviews and check runs. Both Home waiting courses and the paged
GitHub reader and provider contracts passed.
